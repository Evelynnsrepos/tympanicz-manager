// PlayerEngine, part 3: songs without a gap, and equally loud. Shortly before a song ends the next one is opened
// on the idle deck. It starts decoding a moment early, AudioCleanup holds that audio back and joins it to the last
// sample of the old song, and load() then only has to switch decks. Loudness comes as `gain` with the item.
#include "PlayerEngine.h"

#include <QSettings>
#include <cmath>
#include <utility>

namespace {
constexpr int kOpenAheadMs = 20000;
constexpr int kStartMs = 50;     // a deck needs this at most before its first audio
constexpr int kReadyMs = 200;    // audio to have in hand after the join
}

void PlayerEngine::setGapless(bool on)
{
    m_gapless = on;
    QSettings().setValue("player/gapless", on);
    dropNext();
    m_cleanup.setGapless(on);
    emit skipChanged();
}

void PlayerEngine::setEvenLoudness(bool on)
{
    m_even = on;
    QSettings().setValue("player/evenLoudness", on);
    applyVolume();
    emit skipChanged();
}

// A song without tags stays at the level of the one before, so it doesn't jump out, but is never made louder.
double PlayerEngine::loudnessOf(const QVariantMap &info) const
{
    return info.contains("gain") ? std::pow(10.0, qBound(-30.0, info.value("gain").toDouble(), 20.0) / 20) : qMin(m_loudness, 1.0);
}

void PlayerEngine::checkNext()
{
    if (!m_cleanup.canJoin() || !m_nextQueued || m_songXfade > 0 || partial() || m_crossfading || !playing()
        || m_track + 1 < m_tracks.size())
        return;
    const bool exact = deck().duration() > 0;   // not for a stream converted on the fly
    const double left = ((exact ? deck().duration() : m_duration * 1000) - deck().position()) / deck().playbackRate();
    if (left > kOpenAheadMs)
        return;
    if (!m_nextAsked) {
        m_nextAsked = true;
        emit nextWanted();
    }
    QMediaPlayer &idle = m_deck[1 - m_active];
    if (idle.isPlaying() && m_cleanup.heldMs() > 600)
        idle.pause();   // this song is longer than its file says; enough is ready, load() plays on
    if (m_next.isEmpty() || !exact || left > 1500 || m_nextStart.isActive() || idle.isPlaying() || m_cleanup.heldMs() > 0)
        return;
    // Early enough to have kReadyMs in hand after the join, whatever this song has left by then.
    const int early = kStartMs + qMax(0, kReadyMs - m_cleanup.aheadMs(m_active));
    m_nextStart.start(qMax(0, int(left) - early));
}

void PlayerEngine::setNext(const QVariantMap &info)
{
    dropNext();
    m_nextAsked = true;
    const QVariantList tracks = info.value("tracks").toList();
    const QVariantList trims = info.value("trims").toList();
    const bool fromStart = info.value("currentTime").toDouble() <= 0
                           && (trims.isEmpty() || trims.first().toMap().value("start").toDouble() > 0);
    if (!loaded() || tracks.isEmpty() || !fromStart || !m_cleanup.canJoin() || m_crossfading
        || m_fadeOut.state() == QAbstractAnimation::Running || info.value("itemId") == itemId())
        return;
    m_next = info;
    const int idle = 1 - m_active;
    m_cleanup.hold(idle);
    open(m_deck[idle], tracks.first().toMap().value("url").toUrl());
    setNextVolume();
    m_deck[idle].setPlaybackRate(QSettings().value("rate/" + nextId(), 1.0).toDouble());
}

void PlayerEngine::startNext()
{
    if (m_next.isEmpty() || !playing())
        return;
    setNextVolume();
    m_deck[1 - m_active].play();
}

void PlayerEngine::setNextVolume()
{
    const double now = std::exchange(m_loudness, loudnessOf(m_next));
    setDeckVolume(1 - m_active, float(gain()));
    m_loudness = now;
}

void PlayerEngine::dropNext()
{
    m_nextStart.stop();
    m_nextAsked = false;
    if (m_next.isEmpty())
        return;
    m_next.clear();
    m_cleanup.hold(-1);
    m_cleanup.flush(1 - m_active);
    m_deck[1 - m_active].stop();
    m_deck[1 - m_active].setSource({});
}

bool PlayerEngine::nextReady(const QVariantMap &info) const
{
    if (m_next.isEmpty() || info.value("itemId") != m_next.value("itemId") || info.value("episodeId") != m_next.value("episodeId")
        || info.value("currentTime").toDouble() > 0)
        return false;
    const QMediaPlayer &d = m_deck[1 - m_active];
    const auto st = d.mediaStatus();
    return d.error() == QMediaPlayer::NoError
           && (st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferingMedia || st == QMediaPlayer::BufferedMedia);
}

void PlayerEngine::switchToNext(bool autoplay)
{
    const int old = m_active;
    m_nextStart.stop();
    m_nextAsked = false;
    m_next.clear();
    m_pendingSeekMs = -1;
    m_pendingPlay = false;
    m_stalled = false;
    m_syncTimer.stop();
    flushDeck(old);     // skipped before its end
    m_active = 1 - old;   // swap first, so stopping the old deck isn't taken for ours
    m_deck[old].stop();
    m_cleanup.join();   // if its end didn't do that already
    applyVolume();
    deck().setPlaybackRate(m_rate);
    if (!autoplay)
        deck().pause();
    else if (playing())
        playingStateChanged();
    else
        deck().play();
    emit bufferingChanged();
    emit positionChanged();
}

// Skips what this deck decoded and nobody heard yet, unless it is the end of a file that played through.
void PlayerEngine::flushDeck(int index)
{
    if (m_deck[index].mediaStatus() != QMediaPlayer::EndOfMedia)
        m_cleanup.flush(index);
}
