// AudioCleanup: what happens between the decoder and the speakers. With any cleanup option on (mainly for
// audiobooks), or when songs follow each other without a gap, each deck's decoded audio goes through
// QAudioBufferOutput -> CleanupDsp -> PcmOutput instead of straight to QAudioOutput. Also owns pitch correction
// at other speeds and reports silences so the player can rush through them. Exposed to QML as Player.cleanup.
#pragma once

#include <QAudioBufferOutput>
#include <QMediaDevices>
#include <QMutex>
#include <QObject>
#include <QThread>
#include <atomic>

#include "CleanupDsp.h"

class QAudioOutput;
class QMediaPlayer;
class PcmOutput;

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
    ~AudioCleanup() override;
    // Called once by PlayerEngine with its two decks and outputs.
    void wire(QMediaPlayer *decks, QAudioOutput *outputs);
    void setVolume(int deck, float volume);
    void flush(int deck);           // what was decoded and not heard yet is no longer wanted

    // Songs without a gap. The waiting deck's audio is held back until the other deck's file is over and then
    // follows its last sample, on the same output.
    void setGapless(bool on);
    bool canJoin() const { return m_gapless && !m_noBuffers; }
    void hold(int deck);            // this deck has the next song; -1: none
    void join();                    // now, without waiting for the end
    int aheadMs(int deck) const;    // decoded and not heard yet
    int heldMs() const;             // of the next song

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
    bool buffered() const { return (processing() || m_gapless) && !m_noBuffers; }   // not straight to QAudioOutput
    void joinLocked();
    void apply();
    void save() const;
    void onBuffer(int deck, const QAudioBuffer &buffer);

    QMediaPlayer *m_decks = nullptr;
    QAudioOutput *m_outputs = nullptr;
    QAudioBufferOutput *m_buffers[2] = {nullptr, nullptr};
    QMediaDevices m_devices;
    QThread m_thread;                // the outputs live here
    PcmOutput *m_pcm[2];             // m_pcm[i] plays deck i; they swap when songs join
    // onBuffer runs in the decoder's thread. Never call a deck while holding this: it waits for that thread.
    mutable QMutex m_lock;
    int m_held = -1;
    QByteArray m_heldAudio;
    int m_rate[2] = {0, 0};
    CleanupDsp m_dsp[2];
    float m_volume[2] = {1, 1};
    bool m_silent[2] = {false, false};
    CleanupDsp::Settings m_set;
    bool m_skipSilence = false, m_pitch = true, m_gapless = false;
    std::atomic<bool> m_gotBuffer = false;
    bool m_noBuffers = false;        // this system's player can't hand out its audio
};
