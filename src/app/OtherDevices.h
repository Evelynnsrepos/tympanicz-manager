// OtherDevices: the user's devices as remote controls for each other, over their own sync server (`Relay` there).
// This device tells what it plays and carries out commands that arrive, unless the user turned that off. While
// something is `watching` (the phone layout on screen), it also shows what the others play and sends them commands.
#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <functional>

class ChannelMixer;
class MediaRemote;
class PlaybackQueue;
class QNetworkReply;
class SyncClient;

class OtherDevices : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool watching READ watching WRITE setWatching NOTIFY watchingChanged)
    // The others may control this device. Per device, in QSettings.
    Q_PROPERTY(bool allowed READ allowed WRITE setAllowed NOTIFY allowedChanged)
    // [{id, name, playing (either channel), title}]
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    // The one being controlled, or {}: {id, name, loaded, playing, focusedPlaying, buffering, music, itemId, episodeId, title,
    // author, chapter, cover, duration, rate, volume, back, forward (seconds), chaptered, other, movable}
    Q_PROPERTY(QVariantMap current READ current NOTIFY currentChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    // What is up on its channel: [{itemId, episodeId, title, author}], and which of them plays.
    Q_PROPERTY(QVariantList queue READ queue NOTIFY queueChanged)
    Q_PROPERTY(int queueIndex READ queueIndex NOTIFY queueChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY stateChanged)   // the sync server answers
    Q_PROPERTY(bool outdated READ outdated NOTIFY stateChanged)     // it is too old for this

public:
    OtherDevices(SyncClient *sync, MediaRemote *remote, ChannelMixer *mixer, PlaybackQueue *speech, PlaybackQueue *music,
                 QObject *parent = nullptr);
    void setCoverLookup(std::function<QString(const QString &itemId)> f) { m_cover = std::move(f); }
    // Whether another device can play it: not a book that exists only here.
    static bool movable(const QString &itemId) { return !itemId.isEmpty() && !itemId.startsWith("tts_"); }

    bool watching() const { return m_watching; }
    void setWatching(bool on);
    bool allowed() const { return m_allowed; }
    void setAllowed(bool on);
    QVariantList devices() const;
    QVariantMap current() const;
    double position() const;
    QVariantList queue() const { return m_devices.value(m_current).state.value("queue").toList(); }
    int queueIndex() const { return m_devices.value(m_current).state.value("queueIndex", -1).toInt(); }
    bool connected() const { return m_connected; }
    bool outdated() const { return m_outdated; }

    Q_INVOKABLE void select(const QString &id);
    // To the current device: play, pause, next, previous, back, forward, switch, seek (seconds), volume (0..1)
    Q_INVOKABLE void send(const QString &what, const QVariant &arg = {});
    Q_INVOKABLE void jump(int index);                // in `queue`
    Q_INVOKABLE void playHere();                     // what plays there goes on here, and stops there
    Q_INVOKABLE void playThere();                    // the other way around
    Q_INVOKABLE void playItem(const QString &itemId, const QString &episodeId = {});   // there

    // A made audiobook is on the server, or more of it: the others hear booksChanged() right away.
    void tellBooks();

signals:
    void booksChanged();
    void watchingChanged();
    void allowedChanged();
    void devicesChanged();
    void currentChanged();
    void positionChanged();
    void queueChanged();
    void stateChanged();
    void said(const QString &text);
    // For this device:
    void playAsked(const QString &itemId, const QString &episodeId);
    void jumpAsked(int position);
    void takeAsked(const QString &channel, const QVariantMap &state);   // as Handoff::takeOver takes it

private:
    struct Other {
        QString name;
        QVariantMap state;
        double at = 0;             // position when it was told
        qint64 toldAt = 0;         // m_clock then
    };
    struct Order { QString to, what; QJsonValue arg; std::function<void()> done; };

    bool listening() const;
    void restart();                // after a change of what listening() depends on
    void listen();
    void heard(const QJsonObject &answer);
    void lost();                   // nobody can be reached
    void show(const QJsonObject &answer);
    void obey(const QJsonObject &command);
    QVariantMap here() const;      // this device's state, as the others get it
    void publish();
    void order(const QString &what, const QJsonValue &arg = {}, std::function<void()> done = {});
    void sendNext();
    void choose();                 // keeps m_current on a device that is there
    static QVariantMap takeable(const QVariantMap &state, double position);
    double positionOf(const Other &d) const;

    SyncClient *m_sync;
    MediaRemote *m_remote;
    ChannelMixer *m_mixer;
    PlaybackQueue *m_queues[2];    // speech, music
    std::function<QString(const QString &)> m_cover;
    bool m_watching = false, m_allowed = true, m_connected = false, m_outdated = false;

    QPointer<QNetworkReply> m_wait;
    int m_round = 0;               // so an answer to a wait that was given up is not used
    int m_failures = 0;
    QTimer m_retry, m_soon, m_tick;
    qint64 m_since = 0, m_ack = 0;
    QVariantMap m_told;            // what the server has of this device
    bool m_fresh = false;          // the server wants all of it
    bool m_telling = false, m_tellAgain = false;

    qint64 m_books = 0;            // when tellBooks() was called last, ms
    QHash<QString, QVariant> m_booksSeen;   // the others' m_books

    QElapsedTimer m_clock;
    QMap<QString, Other> m_devices;
    QString m_current;
    bool m_chosen = false;         // by the user
    qint64 m_volumeMovedAt = -10000;
    QList<Order> m_orders;         // sent one after the other, so they arrive in this order
    bool m_ordering = false;
};
