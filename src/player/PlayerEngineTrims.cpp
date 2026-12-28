// PlayerEngine, part 2: track trims and the crossfade between songs. Skips trimmed parts by seeking, or with a crossfade
// using the idle deck (it loads the audio after the cut and fades in while the active
// deck fades out, then the decks swap). A trim that reaches the end finishes the item early.
#include "PlayerEngine.h"

#include <QSettings>
#include <QtGlobal>
#include <utility>

void PlayerEngine::cancelCrossfade()
{
    if (!m_crossfading)
        return;
    m_xfade.stop();
    disconnect(m_xfadeLoad);
    m_deck[1 - m_active].pause();
    m_crossfading = false;
    applyVolume();
}

void PlayerEngine::setTrims(const QVariantList &trims)
{
    m_trims = trims;
    emit trimsChanged();
}

void PlayerEngine::checkTrims(double pos)
{
    if (m_crossfading || m_trims.isEmpty() || !playing())
        return;
    for (const QVariant &v : std::as_const(m_trims)) {
        const QVariantMap t = v.toMap();
        const double start = t.value("start").toDouble(), end = t.value("end").toDouble();
        const double fade = qBound(0.0, t.value("fade").toDouble(), 5.0) ;
        if (end <= start)
            continue;
        const bool toEnd = !partial() && end >= m_duration - 0.5;
        // Begin the fade so it completes at the cut; skip straight away if we're already inside.
        if (pos >= start - fade * m_rate && pos < end - 0.3) {
            if (toEnd)
                finishEarly(pos >= start ? 0 : fade);
            else if (fade <= 0 || pos >= start)
                seek(end);
            else
                crossfadeTo(end, fade);
            return;
        }
    }
}

void PlayerEngine::crossfadeTo(double target, double fadeSeconds)
{
    dropNext();   // this needs the idle deck
    m_crossfading = true;
    const int from = m_active, to = 1 - m_active;
    const int track = trackAt(target);
    const qint64 offsetMs = qint64((target - m_tracks[track].start) * 1000);
    QMediaPlayer &next = m_deck[to];
    setDeckVolume(to, 0);
    next.setPlaybackRate(m_rate);

    auto startFade = [this, from, to, track, fadeSeconds, offsetMs] {
        m_deck[to].setPosition(offsetMs);
        m_deck[to].play();
        const float base = float(gain());
        m_xfade.stop();
        m_xfade.disconnect(this);
        m_xfade.setStartValue(0.0);
        m_xfade.setEndValue(1.0);
        m_xfade.setDuration(int(fadeSeconds * 1000));
        connect(&m_xfade, &QVariantAnimation::valueChanged, this, [this, from, to, base](const QVariant &v) {
            const float x = v.toFloat();
            setDeckVolume(from, base * (1 - x));
            setDeckVolume(to, base * x);
        });
        connect(&m_xfade, &QVariantAnimation::finished, this, [this, from, to, track] {
            m_active = to;          // swap first so the old deck's pause isn't treated as ours
            m_track = track;
            m_deck[from].pause();
            m_crossfading = false;
            applyVolume();
            emit positionChanged();
        });
        m_xfade.start();
    };

    if (next.source() == m_tracks[track].url
        && (next.mediaStatus() == QMediaPlayer::LoadedMedia || next.mediaStatus() == QMediaPlayer::BufferedMedia)) {
        startFade();
        return;
    }
    open(next, m_tracks[track].url);
    // One-shot: wait for the idle deck to load before starting the fade.
    m_xfadeLoad = connect(&next, &QMediaPlayer::mediaStatusChanged, this, [this, startFade](QMediaPlayer::MediaStatus st) {
        if (st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia) {
            disconnect(m_xfadeLoad);
            startFade();
        } else if (st == QMediaPlayer::InvalidMedia) {
            disconnect(m_xfadeLoad);
            m_crossfading = false;   // fall back to a plain cut
        }
    });
}

void PlayerEngine::finishEarly(double fadeSeconds)
{
    auto done = [this] {
        m_crossfading = false;
        deck().pause();
        applyVolume();
        m_finished = true;
        reportProgress(true);
        emit finished();
    };
    if (fadeSeconds <= 0) {
        done();
        return;
    }
    m_crossfading = true;
    const float base = float(gain());
    m_xfade.stop();
    m_xfade.disconnect(this);
    m_xfade.setStartValue(1.0);
    m_xfade.setEndValue(0.0);
    m_xfade.setDuration(int(fadeSeconds * 1000));
    connect(&m_xfade, &QVariantAnimation::valueChanged, this, [this, base](const QVariant &v) {
        setDeckVolume(m_active, base * v.toFloat());
    });
    connect(&m_xfade, &QVariantAnimation::finished, this, done);
    m_xfade.start();
}

void PlayerEngine::setSongCrossfade(int s)
{
    m_songXfade = qBound(0, s, 12);
    dropNext();
    QSettings().setValue("player/songCrossfade", m_songXfade);
    emit skipChanged();
}

void PlayerEngine::checkHandoff(double pos)
{
    if (m_songXfade <= 0 || !m_nextQueued || partial() || m_handingOff || m_crossfading || !playing()
        || m_duration < m_songXfade * 3 || pos < m_duration - m_songXfade * m_rate)
        return;
    startHandoff();
}

// Fade the current item out and ask for the next one; load() moves it to the other deck.
void PlayerEngine::startHandoff()
{
    m_handingOff = true;
    const int old = m_active;
    const float base = float(gain());
    m_fadeOut.stop();
    m_fadeOut.disconnect(this);
    m_fadeOut.setStartValue(1.0);
    m_fadeOut.setEndValue(0.0);
    m_fadeOut.setDuration(m_songXfade * 1000);
    connect(&m_fadeOut, &QVariantAnimation::valueChanged, this, [this, old, base](const QVariant &v) {
        setDeckVolume(old, base * v.toFloat());
    });
    connect(&m_fadeOut, &QVariantAnimation::finished, this, [this, old] {
        m_handingOff = false;
        if (old == m_active) {   // nothing came next: just end here
            deck().pause();
            applyVolume();
        } else {
            m_deck[old].stop();
        }
    });
    m_fadeOut.start();
    m_finished = true;
    reportProgress(true);
    emit finished();
}

// Ends the song fade at once: the old song stops, whether or not the next one has taken over.
void PlayerEngine::stopSongFade()
{
    if (m_fadeOut.state() == QAbstractAnimation::Running) {
        m_fadeOut.stop();
        if (!m_handingOff)
            m_deck[1 - m_active].stop();
    }
    m_handingOff = false;
    m_fadeIn.stop();
    applyVolume();
}

void PlayerEngine::takeOverFromHandoff()
{
    m_handingOff = false;
    m_syncTimer.stop();
    m_active = 1 - m_active;
    m_deck[m_active].stop();
    const float base = float(gain());
    setDeckVolume(m_active, 0);
    m_fadeIn.stop();
    m_fadeIn.disconnect(this);
    m_fadeIn.setStartValue(0.0);
    m_fadeIn.setEndValue(1.0);
    m_fadeIn.setDuration(m_songXfade * 1000);
    connect(&m_fadeIn, &QVariantAnimation::valueChanged, this, [this, base](const QVariant &v) {
        setDeckVolume(m_active, base * v.toFloat());
    });
    connect(&m_fadeIn, &QVariantAnimation::finished, this, &PlayerEngine::applyVolume);
    m_fadeIn.start();
}
