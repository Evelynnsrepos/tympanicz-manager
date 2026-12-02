// ChannelMixer implementation: kind detection, engine routing, per-kind volume and the duck ramp.
#include "ChannelMixer.h"

#include "PlayerEngine.h"

#include <QSettings>

ChannelMixer::ChannelMixer(PlayerEngine *main, PlayerEngine *side, QObject *parent)
    : QObject(parent), m_engine{main, side}
{
    QSettings s;
    m_duck = s.value("mixer/duck", true).toBool();
    m_duckLevel = s.value("mixer/duckLevel", 0.3).toDouble();
    m_ramp.setDuration(400);
    connect(&m_ramp, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_current = v.toDouble();
        for (int i = 0; i < 2; ++i)
            m_engine[i]->setDuck(m_kind[i] == "music" ? m_current : 1.0);
    });
    for (int i = 0; i < 2; ++i) {
        PlayerEngine *e = m_engine[i];
        connect(e, &PlayerEngine::playingChanged, this, &ChannelMixer::updateDuck);
        connect(e, &PlayerEngine::volumeChanged, this, [this, i] {
            if (!m_kind[i].isEmpty())
                QSettings().setValue("mixer/volume/" + m_kind[i], m_engine[i]->volume());
        });
    }
}

PlayerEngine *ChannelMixer::route(const QVariantMap &info)
{
    const QString kind = kindOf(info.value("itemId").toString(), info.value("mediaType").toString());
    const bool loaded[2] = {m_engine[0]->loaded(), m_engine[1]->loaded()};
    const int i = pick(kind, m_kind, loaded);
    m_kind[i] = kind;
    PlayerEngine *e = m_engine[i];
    e->setVolume(QSettings().value("mixer/volume/" + kind, e->volume()).toDouble());
    e->setDuck(kind == "music" ? m_current : 1.0);
    updateDuck();
    return e;
}

PlayerEngine *ChannelMixer::holding(const QString &kind) const
{
    for (int i = 0; i < 2; ++i)
        if (m_engine[i]->loaded() && m_kind[i] == kind)
            return m_engine[i];
    return nullptr;
}

QObject *ChannelMixer::side() const { return m_engine[1]; }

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
    bool spoken = m_speaking;
    for (int i = 0; i < 2; ++i)
        spoken = spoken || (m_kind[i] == "spoken" && m_engine[i]->playing());
    const double target = m_duck && spoken ? m_duckLevel : 1.0;
    if (qFuzzyCompare(target, m_current) && m_ramp.state() != QAbstractAnimation::Running)
        return;
    m_ramp.stop();
    m_ramp.setStartValue(m_current);
    m_ramp.setEndValue(target);
    m_ramp.start();
}
