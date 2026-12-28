// Autoplay: keeps the music going when its queue ends, with songs of the user's own music server that go
// with the last one. Adds them while the last song plays, so crossfade and buffering work as always.
// On by default; the switch is `player/autoplay`.
#pragma once

#include <QDeadlineTimer>
#include <QObject>

class NavidromeSource;
class PlaybackQueue;

class Autoplay : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)

public:
    Autoplay(PlaybackQueue *queue, NavidromeSource *navidrome, QObject *parent = nullptr);
    bool on() const;
    void setOn(bool on);   // off also takes out what it added and has not played yet
    void keepGoing();      // call while music plays

signals:
    void changed();

private:
    bool wanted() const;
    PlaybackQueue *m_queue;
    NavidromeSource *m_navidrome;
    QDeadlineTimer m_retry{0};   // after an answer without songs
    bool m_asking = false;
};
