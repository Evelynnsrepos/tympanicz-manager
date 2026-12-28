// MediaRemote implementation: when to report a change, and what each command does to which channel.
#include "MediaRemote.h"

#include "player/ChannelMixer.h"
#include "player/PlayerEngine.h"

#include <utility>

MediaRemote::MediaRemote(ChannelMixer *mixer, QObject *parent) : QObject(parent), m_mixer(mixer)
{
    // Between two songs a player stops for a moment: wait that out.
    m_soon.setSingleShot(true);
    m_soon.setInterval(200);
    connect(&m_soon, &QTimer::timeout, this, [this] {
        const PlayerEngine *e = m_mixer->focusedEngine();
        m_toldAt = e->position();
        m_toldRate = e->playing() && !e->buffering() ? e->rate() : 0;
        m_told.start();
        emit changed();
    });
    connect(m_mixer, &ChannelMixer::focusChanged, &m_soon, qOverload<>(&QTimer::start));
    for (ChannelMixer::Channel c : {ChannelMixer::Speech, ChannelMixer::Music})
        watch(m_mixer->engine(c));
}

void MediaRemote::watch(PlayerEngine *e)
{
    for (auto signal : {&PlayerEngine::playingChanged, &PlayerEngine::bufferingChanged, &PlayerEngine::itemChanged,
                        &PlayerEngine::chapterChanged, &PlayerEngine::rateChanged, &PlayerEngine::skipChanged, &PlayerEngine::errorChanged})
        connect(e, signal, &m_soon, qOverload<>(&QTimer::start));
    connect(e, &PlayerEngine::playingChanged, this, [this, e] {
        if (e->playing())
            m_interrupted.clear();   // the user went on without waiting
    });
    // The other side counts the seconds itself; it only has to hear of jumps.
    connect(e, &PlayerEngine::positionChanged, this, [this, e] {
        if (e == m_mixer->focusedEngine() && m_told.isValid() && !m_soon.isActive()
            && qAbs(e->position() - (m_toldAt + m_toldRate * m_told.elapsed() / 1000.0)) > 2)
            m_soon.start();
    });
}

bool MediaRemote::active(const PlayerEngine *e) { return e->playing() || e->waiting() || e->wasToPlay(); }

QVariantMap MediaRemote::state() const
{
    const PlayerEngine *e = m_mixer->focusedEngine();
    const bool music = m_mixer->focus() == "music";
    const PlayerEngine *other = m_mixer->engine(music ? ChannelMixer::Speech : ChannelMixer::Music);
    return {{"loaded", e->loaded()}, {"playing", active(e) || active(other)}, {"focusedPlaying", active(e)},
            {"buffering", active(e) && (e->buffering() || !e->playing())}, {"music", music},
            {"itemId", e->itemId()}, {"title", e->title()}, {"author", e->author()}, {"chapter", e->chapterTitle()},
            {"cover", e->cover()}, {"position", e->position()}, {"duration", e->duration()}, {"rate", e->rate()},
            {"other", other->loaded() ? other->title() : QString()}, {"error", active(e) ? QString() : e->error()}};
}

void MediaRemote::command(const QString &name, const QString &arg)
{
    PlayerEngine *e = m_mixer->focusedEngine();
    if (name == "play") {
        e->loaded() ? e->play() : emit playLast();
    } else if (name == "pause") {
        m_interrupted.clear();
        m_mixer->focusedEngine()->pause();
    } else if (name == "pauseAll") {
        m_interrupted.clear();
        m_mixer->pauseAll();
    } else if (name == "interrupt") {
        QList<PlayerEngine *> were;
        for (ChannelMixer::Channel c : {ChannelMixer::Speech, ChannelMixer::Music})
            if (active(m_mixer->engine(c)))
                were.append(m_mixer->engine(c));
        m_mixer->pauseAll();
        if (!were.isEmpty())   // a second interruption during the first finds nothing playing
            m_interrupted = were;
    } else if (name == "resume") {
        for (PlayerEngine *was : std::exchange(m_interrupted, {}))
            was->play();
    } else if (name == "next" || name == "previous") {
        const bool next = name == "next";
        if (m_mixer->focus() == "music" || e->chapters().size() < 2)
            next ? emit nextInQueue() : emit previousInQueue();
        else
            next ? e->nextChapter() : e->previousChapter();
    } else if (name == "back") {
        e->skipBack();
    } else if (name == "forward") {
        e->skipForward();
    } else if (name == "seek") {
        e->seek(arg.toDouble());
    } else if (name == "switch") {
        m_mixer->swapFocus();
    }
}
