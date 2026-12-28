// PcmOutput: plays decoded audio (stereo float) through a QAudioSink that lives in an audio thread, so a busy
// interface can't make it stutter. Keeps a short stretch ready, and can go on with the next song's audio
// right behind the last sample of the one before, each at its own volume. Every call works from any thread.
#pragma once

#include <QAudioFormat>
#include <QIODevice>
#include <QMutex>

class QAudioSink;

class PcmOutput : public QIODevice
{
    Q_OBJECT
public:
    static constexpr int kAheadMs = 200;   // kept ready before the sound starts
    static constexpr int kDeviceMs = 100;  // on its way through the device; short, so pause and volume work at once

    explicit PcmOutput(QThread *thread);   // deleteLater() it before the thread ends
    ~PcmOutput() override;

    void add(const QByteArray &frames, int sampleRate);
    void end();                    // nothing follows: play what is left, however short
    void followOn(float volume);   // what is added from now on is the next song, at this volume
    void flush();                  // forget what hasn't been heard yet (a jump, another song)
    void setPaused(bool on);
    void setVolume(float v);
    void restart();                // other headphones or speakers
    int aheadMs() const;           // added and not heard yet

    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return 1 << 20; }   // silence is audio too

protected:
    qint64 readData(char *out, qint64 max) override;
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    void wake();       // m_lock is held
    void startSink();  // in the audio thread, like stopSink
    void stopSink();

    mutable QMutex m_lock;
    QByteArray m_ring;
    int m_rate = 0;
    float m_volume = 1, m_now = 1, m_nextVolume = 1;   // m_now glides to m_volume, so there are no clicks
    qint64 m_nextAt = -1;                              // bytes until the next song's first sample
    bool m_paused = false, m_filling = true, m_ended = false, m_running = false;
    qint64 m_idle = 0;                                 // bytes of silence played in a row
    QAudioSink *m_sink = nullptr;
};
