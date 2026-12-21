// SpotifySource: Spotify through the official Web API only (no audio passes through Tympanicz):
// your playlists, liked songs and search for browsing, and Spotify Connect remote control
// (play, pause, skip, seek, pick device) of the Spotify app or another Connect device.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <functional>

class SpotifyAuth;

class SpotifySource : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY accountChanged)
    Q_PROPERTY(QString clientId READ clientId NOTIFY accountChanged)
    Q_PROPERTY(QString redirectUri READ redirectUri CONSTANT)
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY playlistsChanged)   // [{id, uri, title, cover, songCount}]
    Q_PROPERTY(QVariantList songs READ songs NOTIFY songsChanged)   // [{uri, title, author, album, cover, duration}]
    Q_PROPERTY(QString songsTitle READ songsTitle NOTIFY songsChanged)
    // What Spotify is playing right now: {title, author, cover, duration, position, playing, device} or empty.
    Q_PROPERTY(QVariantMap nowPlaying READ nowPlaying NOTIFY nowPlayingChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)   // [{id, name, type, active}]
    // QML sets this while a Spotify view is on screen; the playback state is only polled then.
    Q_PROPERTY(bool watching READ watching WRITE setWatching NOTIFY watchingChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit SpotifySource(QObject *parent = nullptr);

    // Spotify JSON -> list entries; public for tests. Return an empty map for anything unplayable.
    static QVariantMap entryFromTrack(const QVariantMap &track);
    static QVariantMap playlistEntry(const QVariantMap &playlist);
    static QVariantMap stateFrom(const QVariantMap &player);

    bool signedIn() const;
    QString clientId() const;
    static QString redirectUri();
    QVariantList playlists() const { return m_playlists; }
    QVariantList songs() const { return m_songs; }
    QString songsTitle() const { return m_songsTitle; }
    QVariantMap nowPlaying() const { return m_now; }
    QVariantList devices() const { return m_devices; }
    bool watching() const { return m_poll.isActive(); }
    void setWatching(bool on);
    bool busy() const { return m_busy > 0; }
    QString error() const { return m_error; }

    Q_INVOKABLE void signIn(const QString &clientId);
    Q_INVOKABLE void signOut();
    Q_INVOKABLE void loadPlaylists();
    Q_INVOKABLE void openPlaylist(const QString &id, const QString &title);
    Q_INVOKABLE void openLiked();
    Q_INVOKABLE void search(const QString &query);

    // Plays songs[index] in the open list (with the playlist as context, so Spotify carries on in it).
    Q_INVOKABLE void playSong(int index);
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void loadDevices();
    Q_INVOKABLE void useDevice(const QString &deviceId);
    Q_INVOKABLE void refreshState();

signals:
    void accountChanged();
    void playlistsChanged();
    void songsChanged();
    void nowPlayingChanged();
    void devicesChanged();
    void watchingChanged();
    void busyChanged();
    void errorChanged();

private:
    using Done = std::function<void(int status, const QVariantMap &body)>;
    // Authorized Web API call; path is relative to /v1 or a full "next" URL. Retries once after a 401.
    void call(const QByteArray &verb, const QString &path, const QVariantMap &body, Done done, bool retried = false);
    // Follows "next" links, appending entries made by `make`, up to kMaxItems.
    void collect(const QString &path, const QString &listKey, std::function<QVariantMap(const QVariantMap &)> make,
                 QVariantList acc, std::function<void(const QVariantList &)> done);
    void play(const QVariantMap &body, bool retried = false);
    void setSongs(const QString &title, const QString &contextUri, const QVariantList &songs);
    void setError(const QString &e);
    void reportFailure(int status, const QVariantMap &body);

    static constexpr int kMaxItems = 1000;

    SpotifyAuth *m_auth;
    QNetworkAccessManager m_net;
    QTimer m_poll;
    QVariantList m_playlists, m_songs, m_devices;
    QVariantMap m_now;
    QString m_songsTitle, m_context, m_error, m_device;
    int m_busy = 0;
};
