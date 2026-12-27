// ChannelMixer implementation: routing by kind, focus rules, the listening mode, per-channel
// volume and the duck ramp. Rules are in docs/ui/CHANNELS.md §2.
#include "ChannelMixer.h"

#include "PlayerEngine.h"

#include <QSettings>

ChannelMixer::ChannelMixer(PlayerEngine *speech, PlayerEngine *music, QObject *parent)
    : QObject(parent), m_engine{speech, music}
{
    QSettings s;
    m_duck = s.value("mixer/duck", true).toBool();
    m_duckLevel = s.value("mixer/duckLevel", 0.3).toDouble();
    m_mode = s.value("mixer/mode", "one").toString() == "both" ? "both" : "one";
    m_focus = s.value("mixer/focus", "speech").toString() == "music" ? Music : Speech;
    m_ramp.setDuration(400);
    connect(&m_ramp, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        const bool was = ducking();
        m_current = v.toDouble();
        m_engine[Music]->setDuck(m_current);
        if (was != ducking())
            emit stateChanged();
    });
    for (Channel c : {Speech, Music}) {
        PlayerEngine *e = m_engine[c];
        e->setVolume(s.value("mixer/volume/" + QString(c == Music ? "music" : "spoken"), e->volume()).toDouble());
        connect(e, &PlayerEngine::playingChanged, this, [this, c] { onPlayingChanged(c); });
        connect(e, &PlayerEngine::volumeChanged, this, [e, c] {
            QSettings().setValue("mixer/volume/" + QString(c == Music ? "music" : "spoken"), e->volume());
        });
        connect(e, &PlayerEngine::itemChanged, this, [this, c] {
            // Rule 3: when the focused channel empties, focus moves to the other one.
            const Channel f = focusAfterUnload(m_focus, c, m_engine[1 - c]->loaded());
            if (!m_engine[c]->loaded() && f != m_focus) {
                m_focus = f;
                emit focusChanged();
            }
            emit stateChanged();
        });
    }
}

PlayerEngine *ChannelMixer::route(const QVariantMap &info, bool giveFocus)
{
    const Channel c = channelOf(kindOf(info.value("itemId").toString(), info.value("mediaType").toString()));
    if (giveFocus || !m_engine[1 - c]->loaded())
        setFocus(nameOf(c));
    return m_engine[c];
}

PlayerEngine *ChannelMixer::holding(const QString &kind) const
{
    PlayerEngine *e = m_engine[channelOf(kind)];
    return e->loaded() ? e : nullptr;
}

QObject *ChannelMixer::speechObj() const { return m_engine[Speech]; }
QObject *ChannelMixer::musicObj() const { return m_engine[Music]; }
QObject *ChannelMixer::focusedObj() const { return m_engine[m_focus]; }
QObject *ChannelMixer::sideObj() const { return m_engine[1 - m_focus]; }
bool ChannelMixer::both() const { return m_engine[Speech]->loaded() && m_engine[Music]->loaded(); }
bool ChannelMixer::anyPlaying() const { return m_engine[Speech]->playing() || m_engine[Music]->playing(); }

void ChannelMixer::setFocus(const QString &channel)
{
    const Channel c = channel == "music" ? Music : Speech;
    if (c == m_focus)
        return;
    m_focus = c;
    QSettings().setValue("mixer/focus", nameOf(c));
    emit focusChanged();
}

void ChannelMixer::swapFocus()
{
    if (m_engine[1 - m_focus]->loaded())
        setFocus(nameOf(Channel(1 - m_focus)));
}

void ChannelMixer::setMode(const QString &mode)
{
    const QString m = mode == "both" ? "both" : "one";
    m_sessionBoth = false;
    m_mode = m;
    QSettings().setValue("mixer/mode", m);
    emit modeChanged();
}

void ChannelMixer::pauseAll()
{
    for (PlayerEngine *e : m_engine)
        e->pause();
}

void ChannelMixer::playAll()
{
    if (mode() == "one" && both()) {
        m_sessionBoth = true;   // "Play both" in one-at-a-time mode: both, for this session
        emit modeChanged();
    }
    for (PlayerEngine *e : m_engine)
        if (e->loaded())
            e->play();
}

void ChannelMixer::toggleAll()
{
    anyPlaying() ? pauseAll() : playAll();
}

void ChannelMixer::unloadAll()
{
    for (PlayerEngine *e : m_engine)
        e->unload();
}

void ChannelMixer::reload()
{
    const QSettings s;
    if (s.value("mixer/mode", m_mode).toString() != m_mode)
        setMode(s.value("mixer/mode").toString());
    m_duck = s.value("mixer/duck", m_duck).toBool();
    m_duckLevel = s.value("mixer/duckLevel", m_duckLevel).toDouble();
    emit settingsChanged();
    updateDuck();
    for (Channel c : {Speech, Music})
        if (!m_engine[c]->playing())   // else when it pauses (onPlayingChanged)
            m_engine[c]->setVolume(s.value("mixer/volume/" + QString(c == Music ? "music" : "spoken"), m_engine[c]->volume()).toDouble());
}

void ChannelMixer::onPlayingChanged(Channel c)
{
    if (!m_engine[c]->playing())
        m_engine[c]->setVolume(QSettings().value("mixer/volume/" + QString(c == Music ? "music" : "spoken"), m_engine[c]->volume()).toDouble());
    PlayerEngine *e = m_engine[c], *other = m_engine[1 - c];
    if (e->playing() && other->playing()) {
        const bool pause = pausesOther(mode(), true);
        if (!m_toldCross) {
            m_toldCross = true;
            emit crossStart(nameOf(c), nameOf(Channel(1 - c)), pause, other->position());
        }
        if (pause)
            other->pause();
    }
    updateDuck();
    emit stateChanged();
}

void ChannelMixer::setDuck(bool on)
{
    m_duck = on;
    QSettings().setValue("mixer/duck", on);
    emit settingsChanged();
    updateDuck();
}

void ChannelMixer::setDuckLevel(double level)
{
    m_duckLevel = qBound(0.0, level, 1.0);
    QSettings().setValue("mixer/duckLevel", m_duckLevel);
    emit settingsChanged();
    updateDuck();
}

void ChannelMixer::updateDuck()
{
    const bool speech = m_speaking || m_engine[Speech]->playing();
    // No ducking while Speech is paused: music goes back to its own level over 400 ms (§8).
    const double target = m_duck && speech ? m_duckLevel : 1.0;
    if (qFuzzyCompare(target, m_current) && m_ramp.state() != QAbstractAnimation::Running)
        return;
    m_ramp.stop();
    m_ramp.setStartValue(m_current);
    m_ramp.setEndValue(target);
    m_ramp.start();
}
