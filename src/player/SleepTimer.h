// SleepTimer: counts down a fixed time or waits for the end of the current chapter,
// fades the volume over the last seconds, then asks the player to pause.
#pragma once

#include <QObject>
#include <QTimer>

class SleepTimer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool endOfChapter READ endOfChapter NOTIFY changed)
    Q_PROPERTY(int remaining READ remaining NOTIFY changed)   // seconds, -1 for end-of-chapter mode
    Q_PROPERTY(int fadeSeconds READ fadeSeconds WRITE setFadeSeconds NOTIFY changed)

public:
    explicit SleepTimer(QObject *parent = nullptr);

    bool active() const { return m_active; }
    bool endOfChapter() const { return m_endOfChapter; }
    int remaining() const { return m_endOfChapter ? -1 : m_remaining; }
    int fadeSeconds() const { return m_fade; }
    void setFadeSeconds(int s);

    Q_INVOKABLE void startMinutes(int minutes);
    Q_INVOKABLE void startEndOfChapter();
    Q_INVOKABLE void extend(int minutes = 5);   // also used by "shake to extend" on mobile
    Q_INVOKABLE void cancel();

    // Player feeds this each tick in end-of-chapter mode with seconds left in the chapter.
    void setChapterRemaining(double seconds);
    // Only count down while audio is actually playing.
    void setPlaying(bool playing);

signals:
    void changed();
    void volumeFactor(double factor);   // 1.0 = normal, 0.0 = silent
    void expired();

private:
    void tick();
    void finish();

    QTimer m_timer;
    bool m_active = false, m_endOfChapter = false, m_playing = false;
    int m_remaining = 0, m_fade = 10;
};
