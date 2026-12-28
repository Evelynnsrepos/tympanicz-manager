// MediaRemote: what controls outside the app (Android's notification, lock screen, headset, car) see and do.
// Turns the focused channel into one small state map, and carries out their commands by the rules of
// docs/ui/CHANNELS.md §6. Knows nothing of Android: AndroidMedia carries it there.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class ChannelMixer;
class PlayerEngine;

class MediaRemote : public QObject
{
    Q_OBJECT
public:
    explicit MediaRemote(ChannelMixer *mixer, QObject *parent = nullptr);

    // {loaded, playing (either channel), focusedPlaying, buffering, music, itemId, title, author, chapter, cover, position, duration, rate, other,
    //  error}; times in seconds, `other` is the title waiting on the other channel
    QVariantMap state() const;
    // play, pause, next, previous, back, forward, seek (arg: seconds), switch, all for the channel in front; pauseAll
    // (headphones pulled out, another app took over); and from the system's audio focus:
    // interrupt (something else needs the speaker for a moment) and resume (it is done)
    void command(const QString &name, const QString &arg = {});

signals:
    void changed();         // something in state() did, position only when it jumped
    void playLast();        // play was pressed with nothing loaded
    void nextInQueue();
    void previousInQueue();

private:
    static bool active(const PlayerEngine *e);
    void watch(PlayerEngine *e);

    ChannelMixer *m_mixer;
    QTimer m_soon;                       // several signals of one change become one
    QList<PlayerEngine *> m_interrupted; // what plays on after `resume`
    double m_toldAt = 0, m_toldRate = 0; // position and speed when `changed` was sent last
    QElapsedTimer m_told;
};
