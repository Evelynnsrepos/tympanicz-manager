// PlayerEngine implementation: track switching on a global timeline, pending seeks across
// file loads, chapter tracking, per-item speed, sleep-timer fade, and progress reporting.
#include "PlayerEngine.h"

#include <QSettings>
#include <QtGlobal>
#include <utility>
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
#include <QPlaybackOptions>
#include <chrono>
#endif

PlayerEngine::PlayerEngine(QObject *parent) : QObject(parent)
{
    QSettings s;
    m_skipBack = s.value("player/skipBack", 10).toInt();
    m_skipForward = s.value("player/skipForward", 30).toInt();
    m_volume = s.value("player/volume", 1.0).toDouble();
    m_songXfade = s.value("player/songCrossfade", 0).toInt();
    m_even = s.value("player/evenLoudness", true).toBool();
    m_nextStart.setSingleShot(true);
    m_nextStart.setTimerType(Qt::PreciseTimer);
    connect(&m_nextStart, &QTimer::timeout, this, &PlayerEngine::startNext);
    wireDeck(0);
    wireDeck(1);
    m_cleanup.wire(m_deck, m_out);
    connect(&m_cleanup, &AudioCleanup::silenceChanged, this, [this](int which, bool silent) {
        if (which != m_active || silent == m_rushing || (silent && !m_cleanup.skipSilence()))
            return;
        m_rushing = silent;
        deck().setPlaybackRate(silent ? qMin(m_rate * 2.5, 4.0) : m_rate);
    });
    applyVolume();

    m_syncTimer.setInterval(15000);
    connect(&m_syncTimer, &QTimer::timeout, this, [this] { reportProgress(); });
    connect(&m_sleep, &SleepTimer::volumeFactor, this, [this](double f) { m_fade = f; applyVolume(); });
    connect(&m_sleep, &SleepTimer::expired, this, &PlayerEngine::pause);
}

// Both decks share these handlers; only the active deck's events count.
void PlayerEngine::wireDeck(int index)
{
    QMediaPlayer *d = &m_deck[index];
    connect(d, &QMediaPlayer::positionChanged, this, [this, index] {
        if (index != m_active)
            return;
        emit positionChanged();
        updateChapter();
        const double pos = position();
        checkTrims(pos);
        checkHandoff(pos);
        checkNext();
        if (m_sleep.endOfChapter())
            m_sleep.setChapterRemaining((chapterEnd() - pos) / qMax(0.1, m_rate));
    });
    connect(d, &QMediaPlayer::playbackStateChanged, this, [this, index] {
        if (index != m_active)
            return;
        playingStateChanged();
    });
    connect(d, &QMediaPlayer::mediaStatusChanged, this, [this, index](QMediaPlayer::MediaStatus st) {
        if (index != m_active)
            return;
        emit bufferingChanged();
        if ((st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia) && m_pendingSeekMs >= 0 && m_error.isEmpty()) {
            deck().setPosition(m_pendingSeekMs);
            m_pendingSeekMs = -1;
            if (m_pendingPlay)
                deck().play();
            m_pendingPlay = false;
        }
        if (st == QMediaPlayer::EndOfMedia) {
            if (m_track + 1 < m_tracks.size()) {
                openTrack(m_track + 1, 0, true);
            } else if (partial()) {
                setWaiting(true);
            } else {
                m_finished = true;
                reportProgress(true);
                emit finished();
            }
        }
    });
    connect(d, &QMediaPlayer::errorOccurred, this, [this, index](QMediaPlayer::Error, const QString &msg) {
        if (index == m_active && m_error.isEmpty())   // one broken connection reports dozens of errors
            fail(msg.isEmpty() ? tr("This can't be played") : msg);
    });
}

void PlayerEngine::playingStateChanged()
{
    const bool on = playing();
    m_sleep.setPlaying(on);
    if (on) {
        m_listenClock.start();
        m_syncTimer.start();
    } else {
        m_syncTimer.stop();
        if (loaded() && !m_switching)
            reportProgress();
    }
    emit playingChanged();
}

void PlayerEngine::fail(const QString &message)
{
    m_error = message;
    emit errorChanged();
    // The connection broke off while playing: what is buffered plays on, so get the rest from there. Once per place.
    if (m_pendingSeekMs < 0 && deck().mediaStatus() != QMediaPlayer::InvalidMedia && !m_tracks.value(m_track).url.isLocalFile()
        && qAbs(position() - m_retriedAt) > 5) {
        m_retriedAt = position();
        QTimer::singleShot(1000, this, [this, track = m_track, id = itemId()] {
            if (!m_error.isEmpty() && m_track == track && itemId() == id)
                openTrack(m_track, position() - m_tracks[m_track].start, playing());
        });
        return;
    }
    const double at = position();
    m_pendingPlay |= playing();
    if (playing())
        reportProgress();
    m_switching = true;   // stopping puts the position back to 0, which is no place to save
    deck().stop();
    m_switching = false;
    m_pendingSeekMs = qint64((at - m_tracks.value(m_track).start) * 1000);   // play() tries again from here
    emit failed();
}

void PlayerEngine::load(const QVariantMap &info, bool autoplay)
{
    const bool ready = nextReady(info);
    if (!ready)
        dropNext();
    if (ready && playing())
        deck().pause();   // skipped to the next song: a last progress report
    m_loudness = loudnessOf(info);
    if (m_handingOff)
        takeOverFromHandoff();   // old deck keeps fading out, the new item starts on the other one
    else if (!ready && loaded() && (info.value("itemId") != itemId() || info.value("episodeId") != episodeId()))
        stopDecks();   // the sleep timer goes on: it is for the evening, not for one song
    cancelCrossfade();
    m_finished = false;
    m_retriedAt = -1000;
    m_rushing = false;
    m_waiting = false;
    m_info = info;
    setTimeline(info);
    m_trims = info.value("trims").toList();
    emit trimsChanged();
    m_rate = QSettings().value("rate/" + itemId(), 1.0).toDouble();
    m_listened = 0;
    m_chapterIndex = -1;
    m_track = ready ? 0 : -1;
    m_error.clear();
    if (ready)
        switchToNext(autoplay);
    emit errorChanged();
    emit itemChanged();
    emit rateChanged();
    if (ready || m_tracks.isEmpty())
        return;

    double start = info.value("currentTime").toDouble();
    if (m_duration > 0 && start >= m_duration - 2)
        start = partial() ? m_duration - 0.5 : 0;   // finished items restart from the beginning
    for (const QVariant &v : std::as_const(m_trims)) {   // don't start inside a trimmed part
        const QVariantMap tr = v.toMap();
        if (start >= tr.value("start").toDouble() && start < tr.value("end").toDouble())
            start = qMin(tr.value("end").toDouble(), qMax(0.0, m_duration - 1));
    }
    const int t = trackAt(start);
    applyVolume();
    openTrack(t, start - m_tracks[t].start, autoplay);
}

void PlayerEngine::setTimeline(const QVariantMap &info)
{
    m_tracks.clear();
    for (const QVariant &v : info.value("tracks").toList()) {
        const QVariantMap t = v.toMap();
        m_tracks.append({t.value("url").toUrl(), t.value("startOffset").toDouble(), t.value("duration").toDouble()});
    }
    m_chapters = info.value("chapters").toList();
    m_duration = info.value("duration").toDouble();
    if (m_duration <= 0 && !m_tracks.isEmpty())
        m_duration = m_tracks.last().start + m_tracks.last().length;
}

void PlayerEngine::extend(const QVariantMap &info)
{
    if (!loaded() || info.value("tracks").toList().size() < m_tracks.size())
        return;
    m_info.insert(info);
    m_info.insert("partial", info.value("partial"));   // missing once it is complete
    const QUrl now = m_tracks.value(m_track).url;
    setTimeline(info);
    for (int i = 0; i < m_tracks.size(); ++i)   // a chapter may have come before this one
        if (m_tracks[i].url == now)
            m_track = i;
    if (m_track + 1 < m_tracks.size())
        m_finished = false;   // it was only the end of what there was; play() goes on with the next one
    emit itemChanged();
    updateChapter();
    if (!m_waiting)
        return;
    if (m_track + 1 < m_tracks.size()) {
        setWaiting(false);
        openTrack(m_track + 1, 0, true);
    } else if (!partial()) {   // there was nothing left to say
        setWaiting(false);
        m_finished = true;
        reportProgress(true);
        emit finished();
    }
}

void PlayerEngine::setWaiting(bool on)
{
    if (on != m_waiting) {
        m_waiting = on;
        emit bufferingChanged();
    }
    if (on)
        emit moreNeeded(itemId());
}

int PlayerEngine::trackAt(double seconds) const
{
    for (int i = m_tracks.size() - 1; i >= 0; --i)
        if (seconds >= m_tracks[i].start)
            return i;
    return 0;
}

void PlayerEngine::open(QMediaPlayer &deck, const QUrl &url)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    // MediaStore's addresses wait for the network by themselves; anywhere else a silent server is a broken one.
    QPlaybackOptions options = deck.playbackOptions();
    options.setNetworkTimeout(url.host() == QLatin1String("127.0.0.1") ? std::chrono::minutes(30) : std::chrono::seconds(20));
    deck.setPlaybackOptions(options);
#endif
    deck.setSource(url);
}

void PlayerEngine::openTrack(int index, double offsetInTrack, bool autoplay)
{
    m_track = index;
    m_stalled = m_stalled && deck().source() == m_tracks[index].url;   // MediaStore only tells when it changes
    // Stop first: ending the old file reports "loaded" once more, which must not use up the seek meant for the
    // new one (it restarted the old file mid-switch and playback hung at the start of the next chapter).
    m_pendingSeekMs = -1;
    m_switching = true;    // stopping here is no place to save
    flushDeck(m_active);
    deck().stop();
    if (deck().source() == m_tracks[index].url)
        deck().setSource({});   // setting the same address again does nothing, also after an error
    m_switching = false;
    m_pendingSeekMs = qMax<qint64>(0, qint64(offsetInTrack * 1000));
    m_pendingPlay = autoplay;
    m_error.clear();
    emit errorChanged();
    open(deck(), m_tracks[index].url);
    deck().setPlaybackRate(m_rate);
    if (m_pendingSeekMs == 0) {
        m_pendingSeekMs = -1;
        m_pendingPlay = false;
        if (autoplay)
            deck().play();
    }
}

void PlayerEngine::play()
{
    if (!loaded())
        return;
    if (m_handingOff)
        stopSongFade();   // the same song again (repeat): it must not go on fading out
    if (m_finished)
        seek(0);
    if (!m_error.isEmpty()) {   // the file didn't open or broke off: get it again, from the same place
        openTrack(m_track, position() - m_tracks[m_track].start, true);
        return;
    }
    const bool atEnd = !m_finished && deck().mediaStatus() == QMediaPlayer::EndOfMedia;
    if (atEnd && m_track + 1 < m_tracks.size())
        openTrack(m_track + 1, 0, true);   // made while paused at the end
    else if (atEnd && partial())
        setWaiting(true);
    else
        deck().play();
}

void PlayerEngine::pause()
{
    cancelCrossfade();
    stopSongFade();
    dropNext();   // asked for again when it goes on
    m_pendingPlay = false;   // still loading: stay paused when it's ready
    if (m_waiting)
        setWaiting(false);   // already stopped, at the end
    else
        deck().pause();
}
void PlayerEngine::toggle() { playing() || m_waiting ? pause() : play(); }

void PlayerEngine::stop()
{
    if (!loaded())
        return;
    stopDecks();
    m_sleep.cancel();
}

void PlayerEngine::stopDecks()
{
    cancelCrossfade();
    stopSongFade();
    dropNext();
    setWaiting(false);
    if (playing())
        deck().pause();   // triggers a final progress report
    flushDeck(0);
    flushDeck(1);
    for (QMediaPlayer &d : m_deck) {
        d.stop();
        d.setSource({});
    }
}

void PlayerEngine::unload()
{
    stop();
    m_tracks.clear();
    m_chapters.clear();
    m_info.clear();
    m_track = m_chapterIndex = -1;
    m_duration = 0;
    emit itemChanged();
    emit chapterChanged();
}

bool PlayerEngine::buffering() const
{
    const auto st = deck().mediaStatus();
    return m_waiting || m_stalled || st == QMediaPlayer::LoadingMedia || st == QMediaPlayer::StalledMedia
           || st == QMediaPlayer::BufferingMedia;
}

double PlayerEngine::position() const
{
    if (m_track < 0)
        return m_info.value("currentTime").toDouble();
    if (m_pendingSeekMs >= 0)
        return m_tracks[m_track].start + m_pendingSeekMs / 1000.0;
    return m_tracks[m_track].start + deck().position() / 1000.0;
}

void PlayerEngine::seek(double seconds)
{
    if (!loaded())
        return;
    cancelCrossfade();
    dropNext();
    m_finished = false;
    const bool on = playing() || m_waiting;
    setWaiting(false);
    seconds = qBound(0.0, seconds, qMax(0.0, m_duration - 0.5));
    const int t = trackAt(seconds);
    const double offset = seconds - m_tracks[t].start;
    if (t != m_track || m_stalled) {   // a deck that waits for the network can't jump, one that starts there can
        openTrack(t, offset, on);
    } else if (m_pendingSeekMs >= 0 || deck().mediaStatus() == QMediaPlayer::LoadingMedia) {
        m_pendingSeekMs = qint64(offset * 1000);   // the file is still opening: go there once it is
        m_pendingPlay |= on;
    } else {
        flushDeck(m_active);
        deck().setPosition(qint64(offset * 1000));
        if (on && !playing())
            deck().play();
    }
    emit positionChanged();
    updateChapter();
}

void PlayerEngine::skip(double delta) { seek(position() + delta); }

void PlayerEngine::updateChapter()
{
    const double pos = position();
    int idx = -1;
    for (int i = 0; i < m_chapters.size(); ++i) {
        const QVariantMap c = m_chapters[i].toMap();
        if (pos >= c.value("start").toDouble() && pos < c.value("end").toDouble()) {
            idx = i;
            break;
        }
    }
    if (idx != m_chapterIndex) {
        m_chapterIndex = idx;
        emit chapterChanged();
    }
}

QString PlayerEngine::chapterTitle() const
{
    return m_chapterIndex >= 0 ? m_chapters[m_chapterIndex].toMap().value("title").toString() : QString();
}

double PlayerEngine::chapterStart() const
{
    return m_chapterIndex >= 0 ? m_chapters[m_chapterIndex].toMap().value("start").toDouble() : 0.0;
}

double PlayerEngine::chapterEnd() const
{
    return m_chapterIndex >= 0 ? m_chapters[m_chapterIndex].toMap().value("end").toDouble() : m_duration;
}

void PlayerEngine::seekChapter(int index)
{
    if (index >= 0 && index < m_chapters.size())
        seek(m_chapters[index].toMap().value("start").toDouble());
}

void PlayerEngine::nextChapter()
{
    if (partial() && m_chapterIndex >= 0 && m_chapterIndex + 1 == m_chapters.size() && !m_waiting)
        seek(m_duration);   // to the end of what is made, where it waits for the next one
    else
        seekChapter(m_chapterIndex + 1);
}

void PlayerEngine::previousChapter()
{
    // Like a CD player: restart the chapter unless we're within 3 s of its start.
    if (m_chapterIndex >= 0 && position() - chapterStart() > 3)
        seekChapter(m_chapterIndex);
    else
        seekChapter(qMax(0, m_chapterIndex - 1));
}

void PlayerEngine::setRate(double r)
{
    r = qBound(0.5, r, 3.0);
    if (qFuzzyCompare(r, m_rate))
        return;
    m_rate = r;
    for (QMediaPlayer &d : m_deck)
        d.setPlaybackRate(r);
    if (!itemId().isEmpty())
        QSettings().setValue("rate/" + itemId(), r);
    emit rateChanged();
}

void PlayerEngine::setVolume(double v)
{
    m_volume = qBound(0.0, v, 1.0);
    QSettings().setValue("player/volume", m_volume);
    applyVolume();
    emit volumeChanged();
}

void PlayerEngine::applyVolume()
{
    if (!m_crossfading && m_fadeIn.state() != QAbstractAnimation::Running)   // animations drive volume while they run
        setDeckVolume(m_active, float(gain()));
}

void PlayerEngine::setSkipBackSeconds(int s)
{
    m_skipBack = qBound(1, s, 600);
    QSettings().setValue("player/skipBack", m_skipBack);
    emit skipChanged();
}

void PlayerEngine::setSkipForwardSeconds(int s)
{
    m_skipForward = qBound(1, s, 600);
    QSettings().setValue("player/skipForward", m_skipForward);
    emit skipChanged();
}

void PlayerEngine::setStalled(bool on)
{
    countListening();
    m_stalled = on;
    emit bufferingChanged();
}

void PlayerEngine::countListening()
{
    if (!m_listenClock.isValid())
        return;
    const double seconds = m_listenClock.restart() / 1000.0;   // wall-clock time, as ABS stats expect
    if (!m_stalled)   // silence while waiting for the network is not listening
        m_listened += seconds;
}

void PlayerEngine::reportProgress(bool finishedItem)
{
    countListening();
    if (!playing())
        m_listenClock.invalidate();
    const double pos = finishedItem ? m_duration : position();
    emit progress(m_info, pos, m_listened, finishedItem || (!partial() && m_duration > 0 && pos >= m_duration - 2));
    m_listened = 0;
}
