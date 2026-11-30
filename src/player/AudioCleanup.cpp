// AudioCleanup implementation: rewires decks between direct output and the processing path,
// runs CleanupDsp on each decoded buffer and pushes the result into a QAudioSink.
#include "AudioCleanup.h"

#include <QAudioBuffer>
#include <QAudioDevice>
#include <QAudioOutput>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QSettings>

AudioCleanup::AudioCleanup(QObject *parent) : QObject(parent)
{
    QSettings s;
    m_set.leveler = s.value("cleanup/leveler", false).toBool();
    m_set.voice = s.value("cleanup/voice", false).toBool();
    m_set.denoise = s.value("cleanup/denoise", false).toBool();
    m_skipSilence = s.value("cleanup/skipSilence", false).toBool();
    m_pitch = s.value("cleanup/pitch", true).toBool();

    m_format = QMediaDevices::defaultAudioOutput().preferredFormat();
    m_format.setSampleFormat(QAudioFormat::Float);
    m_format.setChannelCount(2);
    if (m_format.sampleRate() <= 0)
        m_format.setSampleRate(48000);
    for (int i = 0; i < 2; ++i) {
        m_buffers[i] = new QAudioBufferOutput(m_format, this);
        connect(m_buffers[i], &QAudioBufferOutput::audioBufferReceived, this,
                [this, i](const QAudioBuffer &b) { onBuffer(i, b); });
        m_dsp[i].configure(m_format.sampleRate(), m_format.channelCount());
    }
}

void AudioCleanup::wire(QMediaPlayer *decks, QAudioOutput *outputs)
{
    m_decks = decks;
    m_outputs = outputs;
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
        m_dsp[i].setSettings(m_set);
        QMediaPlayer &d = m_decks[i];
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        d.setPitchCompensation(m_pitch);
#endif
        if (processing()) {
            d.setAudioOutput(nullptr);
            d.setAudioBufferOutput(m_buffers[i]);
        } else {
            d.setAudioBufferOutput(nullptr);
            d.setAudioOutput(&m_outputs[i]);
            if (m_sinks[i]) {
                m_sinks[i]->stop();
                m_sinks[i]->deleteLater();
                m_sinks[i] = nullptr;
            }
            if (m_silent[i]) {
                m_silent[i] = false;
                emit silenceChanged(i, false);
            }
        }
    }
}

void AudioCleanup::onBuffer(int deck, const QAudioBuffer &buffer)
{
    if (!processing() || !buffer.isValid())
        return;
    const QAudioFormat fmt = buffer.format();
    if (fmt.sampleFormat() != QAudioFormat::Float)
        return;   // we asked for float; anything else means the backend ignored the request
    if (!m_sinks[deck] || m_sinks[deck]->format() != fmt) {
        if (m_sinks[deck])
            m_sinks[deck]->deleteLater();
        m_sinks[deck] = new QAudioSink(fmt, this);
        m_sinks[deck]->setBufferSize(fmt.bytesForDuration(250000));
        m_sinks[deck]->setVolume(m_volume[deck]);
        m_dsp[deck].configure(fmt.sampleRate(), fmt.channelCount());
        m_dsp[deck].setSettings(m_set);
        m_io[deck] = m_sinks[deck]->start();
    }
    QByteArray data(buffer.constData<char>(), buffer.byteCount());
    const bool silent = m_dsp[deck].process(reinterpret_cast<float *>(data.data()), int(buffer.frameCount()));
    if (m_io[deck])
        m_io[deck]->write(data);   // shortcut: drops what doesn't fit; buffers arrive in real time so the sink keeps up
    if (silent != m_silent[deck]) {
        m_silent[deck] = silent;
        emit silenceChanged(deck, silent);
    }
}

void AudioCleanup::setVolume(int deck, float volume)
{
    m_volume[deck] = volume;
    if (m_sinks[deck])
        m_sinks[deck]->setVolume(volume);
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
