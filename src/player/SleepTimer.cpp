// SleepTimer implementation: one-second countdown, volume fade-out, expiry.
#include "SleepTimer.h"

#include <QtGlobal>

SleepTimer::SleepTimer(QObject *parent) : QObject(parent)
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &SleepTimer::tick);
}

void SleepTimer::setFadeSeconds(int s)
{
    m_fade = qBound(0, s, 60);
    emit changed();
}

void SleepTimer::startMinutes(int minutes)
{
    m_active = true;
    m_endOfChapter = false;
    m_remaining = qMax(1, minutes) * 60;
    m_timer.start();
    emit volumeFactor(1.0);
    emit changed();
}

void SleepTimer::startEndOfChapter()
{
    m_active = true;
    m_endOfChapter = true;
    m_timer.stop();
    emit volumeFactor(1.0);
    emit changed();
}

void SleepTimer::extend(int minutes)
{
    if (!m_active) {
        startMinutes(minutes);
        return;
    }
    if (m_endOfChapter) {
        m_endOfChapter = false;
        m_remaining = 0;
        m_timer.start();
    }
    m_remaining += minutes * 60;
    emit volumeFactor(1.0);
    emit changed();
}

void SleepTimer::cancel()
{
    m_active = false;
    m_endOfChapter = false;
    m_timer.stop();
    emit volumeFactor(1.0);
    emit changed();
}

void SleepTimer::setPlaying(bool playing)
{
    m_playing = playing;
}

void SleepTimer::setChapterRemaining(double seconds)
{
    if (!m_active || !m_endOfChapter)
        return;
    if (m_fade > 0)   // also when there is more left again (seeked back): the volume has to come back too
        emit volumeFactor(qBound(0.0, seconds / m_fade, 1.0));
    if (seconds <= 0.5)
        finish();
}

void SleepTimer::tick()
{
    if (!m_playing)
        return;
    --m_remaining;
    if (m_fade > 0 && m_remaining < m_fade)
        emit volumeFactor(qBound(0.0, double(m_remaining) / m_fade, 1.0));
    emit changed();
    if (m_remaining <= 0)
        finish();
}

void SleepTimer::finish()
{
    m_active = false;
    m_endOfChapter = false;
    m_timer.stop();
    emit changed();
    emit expired();   // player pauses first, then restores volume
    emit volumeFactor(1.0);
}
