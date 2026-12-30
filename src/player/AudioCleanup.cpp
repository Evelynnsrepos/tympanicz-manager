// AudioCleanup implementation: rewires decks between direct output and the processing path, runs CleanupDsp on
// each decoded buffer, passes the result to a PcmOutput, and joins the next song's audio to the one before.
#include "AudioCleanup.h"

#include "PcmOutput.h"
#ifdef TYMPANICZ_PULSE_GUARD
#include "PulseGuard.h"
#endif

#include <QAudioBuffer>
#include <QAudioDevice>
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QSettings>
#include <utility>

AudioCleanup::AudioCleanup(QObject *parent) : QObject(parent)
{
    QSettings s;
    m_set.leveler = s.value("cleanup/leveler", false).toBool();
    m_set.voice = s.value("cleanup/voice", false).toBool();
    m_set.denoise = s.value("cleanup/denoise", false).toBool();
    m_skipSilence = s.value("cleanup/skipSilence", false).toBool();
    m_pitch = s.value("cleanup/pitch", true).toBool();

    // The file's own sample rate where the system plays them all: converting it loses a few samples at the end
    // of every song. Else the rate of the speakers.
    const QAudioDevice speakers = QMediaDevices::defaultAudioOutput();
    QAudioFormat format = speakers.preferredFormat();
    format.setSampleFormat(QAudioFormat::Float);
    format.setChannelCount(2);
    if (format.sampleRate() <= 0)
        format.setSampleRate(48000);
    bool any = true;
    for (const int rate : {44100, 48000, 96000, 192000}) {
        QAudioFormat f = format;
        f.setSampleRate(rate);
        any = any && speakers.isFormatSupported(f);
    }
    m_thread.setObjectName("audio out");
    m_thread.start(QThread::TimeCriticalPriority);
    for (int i = 0; i < 2; ++i) {
        m_pcm[i] = new PcmOutput(&m_thread);
        m_buffers[i] = any ? new QAudioBufferOutput(this) : new QAudioBufferOutput(format, this);
        connect(m_buffers[i], &QAudioBufferOutput::audioBufferReceived, this,
                [this, i](const QAudioBuffer &b) { onBuffer(i, b); }, Qt::DirectConnection);
    }
    connect(&m_devices, &QMediaDevices::audioOutputsChanged, this, [this, was = speakers.id()]() mutable {
        const QByteArray now = QMediaDevices::defaultAudioOutput().id();
        if (now != was)
            for (PcmOutput *p : m_pcm)
                p->restart();
        was = now;
    });
#ifdef TYMPANICZ_PULSE_GUARD
    static const bool once = (PulseGuard::connectHere(), true);
    Q_UNUSED(once)
    PulseGuard::onLost(this, [this] {
        for (PcmOutput *p : m_pcm)
            p->restart();
        if (m_decks && !buffered())
            for (int i = 0; i < 2; ++i) {   // the same output again does nothing
                m_decks[i].setAudioOutput(nullptr);
                m_decks[i].setAudioOutput(&m_outputs[i]);
            }
    });
#endif
}

AudioCleanup::~AudioCleanup()
{
    for (PcmOutput *p : m_pcm)
        p->deleteLater();
    m_thread.quit();
    m_thread.wait();
}

void AudioCleanup::wire(QMediaPlayer *decks, QAudioOutput *outputs)
{
    m_decks = decks;
    m_outputs = outputs;
    for (int i = 0; i < 2; ++i) {
        connect(&decks[i], &QMediaPlayer::playbackStateChanged, this, [this, i](QMediaPlayer::PlaybackState st) {
            QMutexLocker lock(&m_lock);
            if (st != QMediaPlayer::StoppedState)   // at its end, what is left still plays
                m_pcm[i]->setPaused(st == QMediaPlayer::PausedState);
        });
        connect(&decks[i], &QMediaPlayer::positionChanged, this, [this, i, last = qint64(0), played = qint64(0)](qint64 ms) mutable {
            if (m_gotBuffer || !buffered())
                return;
            if (m_decks[i].isPlaying() && ms > last && ms - last < 1000)   // not a jump
                played += ms - last;
            last = ms;
            if (played > 1500) {   // it plays, and no audio came: this backend can't
                m_noBuffers = true;
                apply();
            }
        });
    }
    apply();
}

bool AudioCleanup::pitchCorrectionAvailable() const
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    return m_decks && m_decks[0].pitchCompensationAvailability() != QMediaPlayer::PitchCompensationAvailability::Unavailable;
#else
    return false;
#endif
}

void AudioCleanup::apply()
{
    if (!m_decks)
        return;
    for (int i = 0; i < 2; ++i) {
        {
            QMutexLocker lock(&m_lock);
            m_dsp[i].setSettings(m_set);
        }
        QMediaPlayer &d = m_decks[i];
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        d.setPitchCompensation(m_pitch);
#endif
        if (buffered()) {
            d.setAudioOutput(nullptr);
            d.setAudioBufferOutput(m_buffers[i]);
        } else {
            d.setAudioBufferOutput(nullptr);
            d.setAudioOutput(&m_outputs[i]);
            m_pcm[i]->flush();
        }
        QMutexLocker lock(&m_lock);
        const bool ends = m_silent[i] && !processing();
        m_silent[i] = m_silent[i] && !ends;
        lock.unlock();
        if (ends)
            emit silenceChanged(i, false);
    }
}

// Stereo float at the file's own rate.
static QByteArray stereo(const QAudioBuffer &buffer)
{
    const QAudioFormat f = buffer.format();
    if (f.sampleFormat() == QAudioFormat::Float && f.channelCount() == 2)
        return QByteArray(buffer.constData<char>(), buffer.byteCount());
    QByteArray data(buffer.frameCount() * 2 * qsizetype(sizeof(float)), Qt::Uninitialized);
    float *out = reinterpret_cast<float *>(data.data());
    const char *in = buffer.constData<char>();
    const int channels = f.channelCount(), size = f.bytesPerSample();
    const auto at = [&](int channel) { return f.normalizedSampleValue(in + channel * size); };
    const int center = channels > 2 ? f.channelOffset(QAudioFormat::FrontCenter) : -1;
    for (qsizetype i = 0; i < buffer.frameCount(); ++i, in += channels * size) {
        // shortcut: surround keeps its front channels only; mix the rear ones in when someone has surround music
        const float middle = center >= 0 ? at(center) * 0.7f : 0;
        *out++ = at(0) + middle;
        *out++ = at(channels > 1 ? 1 : 0) + middle;
    }
    return data;
}

void AudioCleanup::onBuffer(int deck, const QAudioBuffer &buffer)
{
    QMutexLocker lock(&m_lock);
    if (!buffer.isValid()) {   // the file is over
        if (m_held == 1 - deck)
            joinLocked();
        else if (m_held != deck)
            m_pcm[deck]->end();
        return;
    }
    m_gotBuffer = true;
    QByteArray data = stereo(buffer);
    const int rate = buffer.format().sampleRate();
    if (rate != m_rate[deck]) {
        m_rate[deck] = rate;
        m_dsp[deck].configure(rate, 2);
    }
    bool silent = false;
    if (processing())
        silent = m_dsp[deck].process(reinterpret_cast<float *>(data.data()), int(buffer.frameCount()));
    if (deck == m_held)
        m_heldAudio += data;
    else
        m_pcm[deck]->add(data, rate);
    const bool changed = silent != m_silent[deck];
    m_silent[deck] = silent;
    lock.unlock();
    if (changed)
        emit silenceChanged(deck, silent);
}

void AudioCleanup::setVolume(int deck, float volume)
{
    QMutexLocker lock(&m_lock);
    m_volume[deck] = volume;
    m_pcm[deck]->setVolume(volume);
}

void AudioCleanup::flush(int deck)
{
    QMutexLocker lock(&m_lock);
    m_pcm[deck]->flush();
}

int AudioCleanup::aheadMs(int deck) const
{
    QMutexLocker lock(&m_lock);
    return m_pcm[deck]->aheadMs();
}

int AudioCleanup::heldMs() const
{
    QMutexLocker lock(&m_lock);
    return m_held < 0 || !m_rate[m_held] ? 0 : int(m_heldAudio.size() / 8 * 1000 / m_rate[m_held]);
}

void AudioCleanup::setGapless(bool on)
{
    m_gapless = on;
    apply();
}

void AudioCleanup::hold(int deck)
{
    QMutexLocker lock(&m_lock);
    m_held = canJoin() ? deck : -1;
    m_heldAudio.clear();
    if (deck >= 0)
        m_rate[deck] = 0;
}

void AudioCleanup::join()
{
    QMutexLocker lock(&m_lock);
    joinLocked();
}

void AudioCleanup::joinLocked()
{
    if (m_held < 0)
        return;
    const int next = std::exchange(m_held, -1), old = 1 - next;
    // Another sample rate needs its own output, which stays silent while the other one plays its last bit.
    if (!m_rate[next] || m_rate[next] == m_rate[old]) {
        std::swap(m_pcm[old], m_pcm[next]);
        m_pcm[next]->followOn(m_volume[next]);
    } else {
        const int rest = m_pcm[old]->aheadMs() + PcmOutput::kDeviceMs;
        m_pcm[next]->add(QByteArray(qsizetype(rest) * m_rate[next] / 1000 * 8, 0), m_rate[next]);
        m_pcm[old]->end();
    }
    if (!m_heldAudio.isEmpty())
        m_pcm[next]->add(std::exchange(m_heldAudio, {}), m_rate[next]);
}

void AudioCleanup::save() const
{
    QSettings s;
    s.setValue("cleanup/leveler", m_set.leveler);
    s.setValue("cleanup/voice", m_set.voice);
    s.setValue("cleanup/denoise", m_set.denoise);
    s.setValue("cleanup/skipSilence", m_skipSilence);
    s.setValue("cleanup/pitch", m_pitch);
}

void AudioCleanup::setLeveler(bool on) { m_set.leveler = on; save(); apply(); emit changed(); }
void AudioCleanup::setVoice(bool on) { m_set.voice = on; save(); apply(); emit changed(); }
void AudioCleanup::setDenoise(bool on) { m_set.denoise = on; save(); apply(); emit changed(); }
void AudioCleanup::setSkipSilence(bool on) { m_skipSilence = on; save(); apply(); emit changed(); }
void AudioCleanup::setPitchCorrection(bool on) { m_pitch = on; save(); apply(); emit changed(); }
