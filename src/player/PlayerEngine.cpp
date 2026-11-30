// PlayerEngine implementation: track switching on a global timeline, pending seeks across
// file loads, chapter tracking, per-item speed, sleep-timer fade, and progress reporting.
// shortcut: single QMediaPlayer deck; the second deck for trims/crossfade lands in step 4 (see ARCHITECTURE.md).
#include "PlayerEngine.h"

#include <QSettings>
#include <QtGlobal>

PlayerEngine::PlayerEngine(QObject *parent) : QObject(parent)
{
    m_player.setAudioOutput(&m_output);
    QSettings s;
    m_skipBack = s.value("player/skipBack", 10).toInt();
    m_skipForward = s.value("player/skipForward", 30).toInt();
    m_volume = s.value("player/volume", 1.0).toDouble();
    applyVolume();

    connect(&m_player, &QMediaPlayer::positionChanged, this, [this] {
        emit positionChanged();
        updateChapter();
        if (m_sleep.endOfChapter())
            m_sleep.setChapterRemaining((chapterEnd() - position()) / qMax(0.1, m_rate));
    });
    connect(&m_player, &QMediaPlayer::playbackStateChanged, this, [this] {
        const bool on = playing();
        m_sleep.setPlaying(on);
        if (on) {
            m_listenClock.start();
            m_syncTimer.start();
        } else {
            m_syncTimer.stop();
            if (loaded())
                reportProgress();
        }
        emit playingChanged();
    });
    connect(&m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus st) {
        emit bufferingChanged();
        if ((st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia) && m_pendingSeekMs >= 0) {
            m_player.setPosition(m_pendingSeekMs);
            m_pendingSeekMs = -1;
            if (m_pendingPlay)
                m_player.play();
            m_pendingPlay = false;
        }
        if (st == QMediaPlayer::EndOfMedia) {
            if (m_track + 1 < m_tracks.size()) {
                openTrack(m_track + 1, 0, true);
            } else {
                reportProgress(true);
                emit finished();
            }
        }
    });
    connect(&m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &msg) {
        m_error = msg;
        emit errorChanged();
    });

    m_syncTimer.setInterval(15000);
    connect(&m_syncTimer, &QTimer::timeout, this, [this] { reportProgress(); });
    connect(&m_sleep, &SleepTimer::volumeFactor, this, [this](double f) { m_fade = f; applyVolume(); });
    connect(&m_sleep, &SleepTimer::expired, this, &PlayerEngine::pause);
}

void PlayerEngine::load(const QVariantMap &info, bool autoplay)
{
    if (loaded() && (info.value("itemId") != itemId() || info.value("episodeId") != episodeId()))
        stop();
    m_info = info;
    m_tracks.clear();
    for (const QVariant &v : info.value("tracks").toList()) {
        const QVariantMap t = v.toMap();
        m_tracks.append({t.value("url").toUrl(), t.value("startOffset").toDouble(), t.value("duration").toDouble()});
    }
    m_chapters = info.value("chapters").toList();
    m_duration = info.value("duration").toDouble();
    if (m_duration <= 0 && !m_tracks.isEmpty())
        m_duration = m_tracks.last().start + m_tracks.last().length;
    m_rate = QSettings().value("rate/" + itemId(), 1.0).toDouble();
    m_listened = 0;
    m_chapterIndex = -1;
    m_track = -1;
    m_error.clear();
    emit errorChanged();
    emit itemChanged();
    emit rateChanged();
    if (m_tracks.isEmpty())
        return;

    double start = info.value("currentTime").toDouble();
    if (m_duration > 0 && start >= m_duration - 2)
        start = 0;   // finished items restart from the beginning
    const int t = trackAt(start);
    openTrack(t, start - m_tracks[t].start, autoplay);
}

int PlayerEngine::trackAt(double seconds) const
{
    for (int i = m_tracks.size() - 1; i >= 0; --i)
        if (seconds >= m_tracks[i].start)
            return i;
    return 0;
}

void PlayerEngine::openTrack(int index, double offsetInTrack, bool autoplay)
{
    m_track = index;
    m_pendingSeekMs = qMax<qint64>(0, qint64(offsetInTrack * 1000));
    m_pendingPlay = autoplay;
    m_player.setSource(m_tracks[index].url);
    m_player.setPlaybackRate(m_rate);
    if (m_pendingSeekMs == 0) {
        m_pendingSeekMs = -1;
        m_pendingPlay = false;
        if (autoplay)
            m_player.play();
    }
}

void PlayerEngine::play()
{
    if (!loaded())
        return;
    if (m_player.mediaStatus() == QMediaPlayer::EndOfMedia && m_track == m_tracks.size() - 1)
        seek(0);
    m_player.play();
}

void PlayerEngine::pause() { m_player.pause(); }
void PlayerEngine::toggle() { playing() ? pause() : play(); }

void PlayerEngine::stop()
{
    if (!loaded())
        return;
    if (playing())
        m_player.pause();   // triggers a final progress report
    m_player.stop();
    m_player.setSource({});
    m_sleep.cancel();
}

bool PlayerEngine::buffering() const
{
    const auto st = m_player.mediaStatus();
    return st == QMediaPlayer::LoadingMedia || st == QMediaPlayer::StalledMedia
           || st == QMediaPlayer::BufferingMedia;
}

double PlayerEngine::position() const
{
    if (m_track < 0)
        return m_info.value("currentTime").toDouble();
    if (m_pendingSeekMs >= 0)
        return m_tracks[m_track].start + m_pendingSeekMs / 1000.0;
    return m_tracks[m_track].start + m_player.position() / 1000.0;
}

void PlayerEngine::seek(double seconds)
{
    if (!loaded())
        return;
    seconds = qBound(0.0, seconds, qMax(0.0, m_duration - 0.5));
    const int t = trackAt(seconds);
    const double offset = seconds - m_tracks[t].start;
    if (t != m_track) {
        openTrack(t, offset, playing());
    } else {
        m_player.setPosition(qint64(offset * 1000));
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

void PlayerEngine::nextChapter() { seekChapter(m_chapterIndex + 1); }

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
    m_player.setPlaybackRate(r);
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

void PlayerEngine::applyVolume() { m_output.setVolume(float(m_volume * m_fade)); }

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

void PlayerEngine::reportProgress(bool finishedItem)
{
    if (m_listenClock.isValid()) {
        m_listened += m_listenClock.restart() / 1000.0;   // wall-clock time, as ABS stats expect
        if (!playing())
            m_listenClock.invalidate();
    }
    const double pos = finishedItem ? m_duration : position();
    emit progress(m_info, pos, m_listened, finishedItem || (m_duration > 0 && pos >= m_duration - 2));
    m_listened = 0;
}
