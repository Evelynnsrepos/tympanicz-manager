// AudioCleanup: optional processing between the decoder and the speakers, mainly for audiobooks.
// When any option is on, each deck's decoded audio goes through QAudioBufferOutput -> CleanupDsp
// -> QAudioSink instead of straight to QAudioOutput. Also owns pitch correction at other speeds
// and reports silences so the player can rush through them. Exposed to QML as Player.cleanup.
#pragma once

#include <QAudioBufferOutput>
#include <QAudioSink>
#include <QObject>
#include <QPointer>

#include "CleanupDsp.h"

class QAudioOutput;
class QMediaPlayer;

class AudioCleanup : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool leveler READ leveler WRITE setLeveler NOTIFY changed)        // even out loud/quiet narration
    Q_PROPERTY(bool voice READ voice WRITE setVoice NOTIFY changed)              // clearer speech EQ
    Q_PROPERTY(bool denoise READ denoise WRITE setDenoise NOTIFY changed)        // hum and hiss between words
    Q_PROPERTY(bool skipSilence READ skipSilence WRITE setSkipSilence NOTIFY changed)
    Q_PROPERTY(bool pitchCorrection READ pitchCorrection WRITE setPitchCorrection NOTIFY changed)
    Q_PROPERTY(bool pitchCorrectionAvailable READ pitchCorrectionAvailable CONSTANT)

public:
    explicit AudioCleanup(QObject *parent = nullptr);
    // Called once by PlayerEngine with its two decks and outputs.
    void wire(QMediaPlayer *decks, QAudioOutput *outputs);
    void setVolume(int deck, float volume);

    bool leveler() const { return m_set.leveler; }
    void setLeveler(bool on);
    bool voice() const { return m_set.voice; }
    void setVoice(bool on);
    bool denoise() const { return m_set.denoise; }
    void setDenoise(bool on);
    bool skipSilence() const { return m_skipSilence; }
    void setSkipSilence(bool on);
    bool pitchCorrection() const { return m_pitch; }
    void setPitchCorrection(bool on);
    bool pitchCorrectionAvailable() const;

signals:
    void changed();
    void silenceChanged(int deck, bool silent);

private:
    bool processing() const { return m_set.leveler || m_set.voice || m_set.denoise || m_skipSilence; }
    void apply();
    void save() const;
    void onBuffer(int deck, const QAudioBuffer &buffer);

    QMediaPlayer *m_decks = nullptr;
    QAudioOutput *m_outputs = nullptr;
    QAudioBufferOutput *m_buffers[2] = {nullptr, nullptr};
    QAudioSink *m_sinks[2] = {nullptr, nullptr};
    QPointer<QIODevice> m_io[2];
    CleanupDsp m_dsp[2];
    QAudioFormat m_format;
    float m_volume[2] = {1, 1};
    bool m_silent[2] = {false, false};
    CleanupDsp::Settings m_set;
    bool m_skipSilence = false, m_pitch = true;
};
