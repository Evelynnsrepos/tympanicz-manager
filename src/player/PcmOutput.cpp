// PcmOutput implementation: a locked buffer the sink reads from, with silence while there is nothing to play.
#include "PcmOutput.h"

#include <QAudioSink>
#include <QMediaDevices>
#include <QThread>
#include <cstring>

namespace {
constexpr int kFrame = 2 * sizeof(float);
}

PcmOutput::PcmOutput(QThread *thread)
{
    open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    moveToThread(thread);
}

PcmOutput::~PcmOutput() { stopSink(); }

void PcmOutput::add(const QByteArray &frames, int sampleRate)
{
    QMutexLocker lock(&m_lock);
    if (sampleRate != m_rate) {
        m_rate = sampleRate;
        m_ring.clear();
        m_nextAt = -1;
        m_filling = true;
        m_running = false;   // the sink must start again at the new rate
    }
    m_ring += frames;
    if (const qint64 most = qint64(m_rate) * 5 * kFrame; m_ring.size() > most) {   // no speakers here take it
        m_nextAt = qMax<qint64>(-1, m_nextAt - (m_ring.size() - most));
        m_ring = m_ring.last(most);
    }
    m_ended = false;
    wake();
}

void PcmOutput::end()
{
    QMutexLocker lock(&m_lock);
    m_ended = true;
}

void PcmOutput::followOn(float volume)
{
    QMutexLocker lock(&m_lock);
    m_nextAt = m_ring.size();
    m_nextVolume = volume;
    m_paused = false;
}

void PcmOutput::flush()
{
    QMutexLocker lock(&m_lock);
    m_ring.clear();
    if (m_nextAt >= 0)
        m_nextAt = 0;
    m_filling = true;
}

void PcmOutput::setPaused(bool on)
{
    QMutexLocker lock(&m_lock);
    m_paused = on;
    if (!on && !m_ring.isEmpty())
        wake();
}

void PcmOutput::setVolume(float v)
{
    QMutexLocker lock(&m_lock);
    (m_nextAt >= 0 ? m_nextVolume : m_volume) = v;   // the end of the song before keeps its own
}

int PcmOutput::aheadMs() const
{
    QMutexLocker lock(&m_lock);
    return m_rate ? int(m_ring.size() / kFrame * 1000 / m_rate) : 0;
}

void PcmOutput::wake()
{
    if (m_running)
        return;
    m_running = true;
    m_idle = 0;
    QMetaObject::invokeMethod(this, [this] { startSink(); }, Qt::QueuedConnection);
}

void PcmOutput::restart()
{
    QMetaObject::invokeMethod(this, [this] {
        if (m_sink)
            startSink();
    }, Qt::QueuedConnection);
}

void PcmOutput::startSink()
{
    stopSink();
    QAudioFormat format;
    format.setSampleFormat(QAudioFormat::Float);
    format.setChannelConfig(QAudioFormat::ChannelConfigStereo);
    {
        QMutexLocker lock(&m_lock);
        format.setSampleRate(m_rate);
    }
    m_sink = new QAudioSink(QMediaDevices::defaultAudioOutput(), format, this);
    m_sink->setBufferSize(format.bytesForDuration(kDeviceMs * 1000));
    m_sink->start(this);
}

void PcmOutput::stopSink()
{
    if (!m_sink)
        return;
    m_sink->stop();
    delete m_sink;
    m_sink = nullptr;
}

qint64 PcmOutput::readData(char *out, qint64 max)
{
    QMutexLocker lock(&m_lock);
    max -= max % kFrame;
    if (m_filling && (m_ended || m_ring.size() >= qint64(m_rate) * kAheadMs / 1000 * kFrame)) {
        m_filling = false;
        m_now = m_volume;   // nothing was heard, so nothing to glide from
    }
    const qint64 n = m_paused || m_filling ? 0 : qMin<qint64>(max, m_ring.size());
    float *to = reinterpret_cast<float *>(out);
    const float *from = reinterpret_cast<const float *>(m_ring.constData());
    const float step = 100.0f / qMax(1, m_rate);   // from silent to full in 10 ms
    for (qint64 at = 0; at < n; at += kFrame) {
        if (at == m_nextAt)
            m_now = m_volume = m_nextVolume;
        else if (m_now != m_volume)
            m_now += qBound(-step, m_volume - m_now, step);
        *to++ = *from++ * m_now;
        *to++ = *from++ * m_now;
    }
    if (m_nextAt >= 0)
        m_nextAt = n > m_nextAt ? -1 : m_nextAt - n;
    m_ring.remove(0, n);
    std::memset(out + n, 0, size_t(max - n));
    if (m_ring.isEmpty())
        m_filling = true;   // ran dry: gather some again instead of crackling
    m_idle = n ? 0 : m_idle + max;
    if (m_idle > qint64(m_rate) * 2 * kFrame && m_running) {   // two seconds of nothing: let the device sleep
        m_running = false;
        QMetaObject::invokeMethod(this, [this] {
            QMutexLocker again(&m_lock);
            const bool still = !m_running;
            again.unlock();
            if (still)
                stopSink();
        }, Qt::QueuedConnection);
    }
    return max;
}
