// NavidromeSource: music from a Navidrome (or any Subsonic API) server: sign in, albums, playlists,
// search, stream URLs (optionally transcoded to AAC), offline download specs, liked songs and play counts.
// Also artist pages and songs similar to one (NavidromeDiscover.cpp).
// Items get ids "nd:<songId>". Only a salted token is stored, never the password.
#pragma once

#include <QHash>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <functional>

class NavidromeSource : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY accountChanged)
    Q_PROPERTY(QString username READ username NOTIFY accountChanged)
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY accountChanged)
    // Stream as AAC 256k instead of the original file (for iPhones with Opus files, or mobile data).
    Q_PROPERTY(bool transcode READ transcode WRITE setTranscode NOTIFY transcodeChanged)
    Q_PROPERTY(QVariantList albums READ albums NOTIFY albumsChanged)         // [{id, title, author, cover, year, songCount}]
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY playlistsChanged) // [{id, title, songCount, cover}]
    Q_PROPERTY(QVariantList songs READ songs NOTIFY songsChanged)           // queue entries of the open album/playlist/search
    Q_PROPERTY(QString songsTitle READ songsTitle NOTIFY songsChanged)
    Q_PROPERTY(QString songsKind READ songsKind NOTIFY songsChanged)        // album, playlist, liked; empty for a search
    Q_PROPERTY(QString songsId READ songsId NOTIFY songsChanged)            // of a search: what was searched for
    // The open artist page: {id, name, cover, about, albums, topSongs, songs, similar: [{id, title, cover}], loading}
    Q_PROPERTY(QVariantMap artist READ artist NOTIFY artistChanged)
    Q_PROPERTY(int likedCount READ likedCount NOTIFY likedChanged)           // use it in bindings that call isLiked()
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit NavidromeSource(QObject *parent = nullptr);

    static bool owns(const QString &itemId) { return itemId.startsWith("nd:"); }
    // Subsonic token auth: md5(password + salt) as hex. Public for tests.
    static QString tokenFor(const QString &password, const QString &salt);

    QString serverUrl() const { return m_url; }
    QString username() const { return m_user; }
    bool signedIn() const { return !m_token.isEmpty(); }
    bool transcode() const { return m_transcode; }
    void setTranscode(bool on);
    QVariantList albums() const { return m_albums; }
    QVariantList playlists() const { return m_playlists; }
    QVariantList songs() const { return m_songs; }
    QString songsTitle() const { return m_songsTitle; }
    QString songsKind() const { return m_songsKind; }
    QString songsId() const { return m_songsId; }
    QVariantMap artist() const { return m_artist; }
    bool busy() const { return m_busy > 0; }
    QString error() const { return m_error; }

    Q_INVOKABLE void signIn(const QString &url, const QString &user, const QString &password);
    Q_INVOKABLE void signOut();
    QJsonObject login() const;                  // for another device: {server, username, salt, token}, or {}
    void useLogin(const QJsonObject &login);    // from another device; kept also while the server can't be reached
    // sort: newest, alphabeticalByName, alphabeticalByArtist, frequent, recent, random
    Q_INVOKABLE void loadAlbums(const QString &sort = QStringLiteral("newest"));
    void reloadAlbums() { if (signedIn()) loadAlbums(m_albumSort); }   // new songs on the server
    Q_INVOKABLE void loadPlaylists();
    Q_INVOKABLE void openAlbum(const QString &id, const QString &title);
    Q_INVOKABLE void openPlaylist(const QString &id, const QString &title);
    Q_INVOKABLE void search(const QString &query);

    // Song search for other modules: answers with queue entries and leaves `songs` alone.
    void find(const QString &query, std::function<void(bool ok, const QVariantList &)> done);
    QString coverFor(const QString &itemId) const;

    // PlayerEngine info for "nd:<id>"; calls done with an empty map on failure.
    void resolve(const QString &itemId, std::function<void(const QVariantMap &)> done);
    // The loudness tags of a song seen before: {trackGain, albumGain} in dB, empty when it has none.
    QVariantMap loudness(const QString &itemId) const { return m_known.value(itemId.mid(3)).value("replayGain").toMap(); }
    // What DownloadManager needs to save a song (original file + cover); empty when the server doesn't answer.
    void downloadSpec(const QString &itemId, std::function<void(const QVariantMap &)> done);

    // Liked songs and plays (NavidromeSync.cpp): both also work offline and reach the server later.
    int likedCount() const { return int(m_liked.size()); }
    Q_INVOKABLE bool isLiked(const QString &itemId) const { return m_liked.contains(itemId); }
    Q_INVOKABLE void setLiked(const QString &itemId, bool on);
    Q_INVOKABLE void openLiked();
    void loadLiked(std::function<void(bool ok, const QVariantList &)> done = {});
    // The songs of an album or playlist, without opening it.
    void songsOf(const QString &kind, const QString &id, std::function<void(bool ok, const QVariantList &)> done);
    // Tells the server a song was played to the end (play counts, "most played").
    void scrobble(const QString &itemId);

    // Artist pages and similar songs (NavidromeDiscover.cpp).
    Q_INVOKABLE void openArtist(const QString &name, const QString &id = {});   // without an id the name is looked up
    Q_INVOKABLE void openArtistOf(const QString &itemId, const QString &name);
    // Up to `count` songs of this library that go with a song, none of them in `skip` (item ids).
    void similarTo(const QString &itemId, const QStringList &skip, int count, std::function<void(const QVariantList &)> done);

    // Every song played at least once, for the yearly wrapped: [{itemId, title, author, duration, plays, created}].
    void playedSongs(std::function<void(bool ok, const QVariantList &)> done) { playedPage(0, {}, std::move(done)); }

signals:
    void artistChanged();
    void accountChanged();
    void transcodeChanged();
    void albumsChanged();
    void playlistsChanged();
    void songsChanged();
    void likedChanged();
    void busyChanged();
    void errorChanged();

private:
    void keepLogin(bool someoneElse);
    struct SongCall { QString method, key; QList<QPair<QString, QString>> params; };
    void collectSongs(QList<SongCall> calls, const QStringList &skip, const QString &artist, int count, QVariantList found,
                      std::function<void(const QVariantList &)> done);
    void playedPage(int offset, QVariantList found, std::function<void(bool ok, const QVariantList &)> done);
    void loadArtist(const QString &id, int run);
    void setArtist(const QVariantMap &values);
    QVariantMap albumEntry(const QVariantMap &album) const;   // Subsonic album -> what `albums` holds
    void loadAlbumPage(const QString &sort, int offset, int run);
    QUrl apiUrl(const QString &method, const QList<QPair<QString, QString>> &params = {}) const;
    void call(const QString &method, const QList<QPair<QString, QString>> &params,
              std::function<void(const QVariantMap &)> ok, std::function<void()> fail = {});
    void withSong(const QString &itemId, std::function<void(const QVariantMap &)> ok, std::function<void()> fail);
    QVariantMap entryFor(const QVariantMap &song);   // Subsonic song -> queue entry; remembers it
    void showSongs(const QString &title, const QVariantList &entries, const QString &kind = {}, const QString &id = {});
    void startSongs(const QString &title, const QString &kind, const QString &id);
    void openList(const QString &kind, const QString &id, const QString &title);
    void loadState();
    void saveState() const;
    void forgetState();
    void wait(const QString &method, const QVariantMap &params);
    void sendWaiting();
    void setError(const QString &e);

    QNetworkAccessManager m_net;
    QString m_url, m_user, m_salt, m_token, m_error, m_songsTitle, m_songsKind, m_songsId, m_albumSort = "newest";
    bool m_transcode = false;
    QVariantList m_albums, m_playlists, m_songs;
    QHash<QString, QVariantMap> m_known;   // song id -> Subsonic song, for resolve() without a request
    QStringList m_liked;      // item ids, newest first
    QVariantList m_waiting;   // [{method, params}] the server doesn't know yet
    QTimer m_retry;
    bool m_sending = false;
    QVariantMap m_artist;
    int m_artistRun = 0;  // the newest openArtist, likewise
    int m_albumRun = 0;   // the newest loadAlbums; answers for older ones are dropped
    int m_busy = 0;
};
