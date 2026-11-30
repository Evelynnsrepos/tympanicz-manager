// PlayerEngine, part 2: track trims. Skips trimmed parts by seeking, or with a crossfade
// using the idle deck (it loads the audio after the cut and fades in while the active
// deck fades out, then the decks swap). A trim that reaches the end finishes the item early.
#include "PlayerEngine.h"

#include <QtGlobal>
#include <memory>
#include <utility>

void PlayerEngine::cancelCrossfade()
{
    if (!m_crossfading)
        return;
    m_xfade.stop();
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
        const bool toEnd = end >= m_duration - 0.5;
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
    m_crossfading = true;
    const int from = m_active, to = 1 - m_active;
    const int track = trackAt(target);
    const qint64 offsetMs = qint64((target - m_tracks[track].start) * 1000);
    QMediaPlayer &next = m_deck[to];
    m_out[to].setVolume(0);
    next.setPlaybackRate(m_rate);

    auto startFade = [this, from, to, track, fadeSeconds, offsetMs] {
        m_deck[to].setPosition(offsetMs);
        m_deck[to].play();
        const float base = float(m_volume * m_fade);
        m_xfade.stop();
        m_xfade.disconnect(this);
        m_xfade.setStartValue(0.0);
        m_xfade.setEndValue(1.0);
        m_xfade.setDuration(int(fadeSeconds * 1000));
        connect(&m_xfade, &QVariantAnimation::valueChanged, this, [this, from, to, base](const QVariant &v) {
            const float x = v.toFloat();
            m_out[from].setVolume(base * (1 - x));
            m_out[to].setVolume(base * x);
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
    next.setSource(m_tracks[track].url);
    // One-shot: wait for the idle deck to load before starting the fade.
    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(&next, &QMediaPlayer::mediaStatusChanged, this, [this, conn, startFade](QMediaPlayer::MediaStatus st) {
        if (st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia) {
            disconnect(*conn);
            startFade();
        } else if (st == QMediaPlayer::InvalidMedia) {
            disconnect(*conn);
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
    const float base = float(m_volume * m_fade);
    m_xfade.stop();
    m_xfade.disconnect(this);
    m_xfade.setStartValue(1.0);
    m_xfade.setEndValue(0.0);
    m_xfade.setDuration(int(fadeSeconds * 1000));
    connect(&m_xfade, &QVariantAnimation::valueChanged, this, [this, base](const QVariant &v) {
        m_out[m_active].setVolume(base * v.toFloat());
    });
    connect(&m_xfade, &QVariantAnimation::finished, this, done);
    m_xfade.start();
}
