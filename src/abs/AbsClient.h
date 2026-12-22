// AbsClient: Audiobookshelf REST client. Handles login/token, libraries, items,
// personalized shelves, playback sessions and progress updates. Results arrive as
// QVariant maps/lists through signals so QML and other modules can use them directly.
#pragma once

#include <QHash>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantMap>
#include <functional>

class AbsClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY sessionChanged)
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY sessionChanged)
    Q_PROPERTY(QString username READ username NOTIFY sessionChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QVariantList libraries READ libraries NOTIFY librariesChanged)
    Q_PROPERTY(QVariantList accounts READ accounts NOTIFY sessionChanged)   // [{server, username, current}]
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY playlistsChanged)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY statsChanged)

public:
    explicit AbsClient(QObject *parent = nullptr);

    bool loggedIn() const { return !m_token.isEmpty(); }
    bool online() const { return m_online; }
    bool busy() const { return m_pending > 0; }
    QString serverUrl() const { return m_server; }
    QString username() const { return m_username; }
    QString token() const { return m_token; }
    QString error() const { return m_error; }
    QVariantList libraries() const { return m_libraries; }

    // Progress for one item as last reported by the server (empty map if none).
    QVariantMap progressFor(const QString &itemId, const QString &episodeId = {}) const;

    Q_INVOKABLE void login(const QString &server, const QString &username, const QString &password);
    Q_INVOKABLE void logout();
    void forgetAll();                              // delete every saved login from the keychain
    Q_INVOKABLE void restoreSession();             // reuse the saved token, if any
    Q_INVOKABLE void switchAccount(int index);     // index into accounts
    QVariantList accounts() const;
    Q_INVOKABLE void fetchLibraries();
    Q_INVOKABLE void fetchItems(const QString &libraryId);
    Q_INVOKABLE void fetchShelves(const QString &libraryId);
    Q_INVOKABLE void fetchItem(const QString &itemId);
    Q_INVOKABLE QString coverUrl(const QString &itemId) const;
    Q_INVOKABLE QString mediaUrl(const QString &contentUrl) const;   // adds server + token

    // Bookmarks are stored on the server per user: [{libraryItemId, title, time, createdAt}]
    Q_INVOKABLE QVariantList bookmarksFor(const QString &itemId) const;
    Q_INVOKABLE void addBookmark(const QString &itemId, double time, const QString &title);
    Q_INVOKABLE void removeBookmark(const QString &itemId, double time);

    // Playlists, collections and listening stats (AbsLists.cpp)
    QVariantList playlists() const { return m_playlists; }
    QVariantMap stats() const { return m_stats; }
    Q_INVOKABLE void fetchPlaylists();
    Q_INVOKABLE void createPlaylist(const QString &name, const QString &libraryId,
                                    const QString &itemId = {}, const QString &episodeId = {});
    Q_INVOKABLE void addToPlaylist(const QString &playlistId, const QString &itemId, const QString &episodeId = {});
    Q_INVOKABLE void removeFromPlaylist(const QString &playlistId, const QString &itemId, const QString &episodeId = {});
    Q_INVOKABLE void deletePlaylist(const QString &playlistId);
    // Playlist or collection contents as queue entries [{itemId, episodeId, title, author}].
    Q_INVOKABLE QVariantList playlistEntries(const QVariantMap &playlist) const;
    Q_INVOKABLE void fetchCollections(const QString &libraryId);
    // {totalTime, today, streakDays, week: [{label, seconds}], top: [{title, author, seconds}]}
    Q_INVOKABLE void fetchStats();

    // Playback sessions (server-side listening stats + progress).
    void startPlayback(const QString &itemId, const QString &episodeId = {});
    void syncSession(const QString &sessionId, double currentTime, double timeListened, double duration);
    void closeSession(const QString &sessionId, double currentTime, double timeListened, double duration);
    // Raw GET for modules that need a private reply (e.g. downloads fetching item details).
    void getJson(const QString &path, std::function<void(const QJsonDocument &)> ok,
                 std::function<void(int status, const QString &message)> fail = {})
    {
        request("GET", path, {}, std::move(ok), std::move(fail));
    }
    void postJson(const QString &path, const QJsonDocument &body, std::function<void(const QJsonDocument &)> ok,
                  std::function<void(int status, const QString &message)> fail = {})
    {
        request("POST", path, body, std::move(ok), std::move(fail));
    }
    // Direct progress write, used for offline progress replay.
    // Re-reads one item's progress from the server (another device may have moved it), then
    // calls done, also when offline or on error so callers can always continue.
    void fetchProgress(const QString &itemId, const QString &episodeId, std::function<void()> done);
    void updateProgress(const QString &itemId, const QString &episodeId, const QVariantMap &progress,
                        std::function<void(bool ok)> done = {});

signals:
    void sessionChanged();
    void onlineChanged();
    void busyChanged();
    void errorChanged();
    void librariesChanged();
    void progressChanged();
    void bookmarksChanged();
    void playlistsChanged();
    void statsChanged();
    void collectionsLoaded(const QString &libraryId, const QVariantList &collections);
    void itemsLoaded(const QString &libraryId, const QVariantList &items);
    void shelvesLoaded(const QString &libraryId, const QVariantList &shelves);
    void itemLoaded(const QVariantMap &item);
    void playbackStarted(const QVariantMap &session);
    void playbackFailed(const QString &message);

private:
    using Handler = std::function<void(const QJsonDocument &doc)>;
    using ErrorHandler = std::function<void(int status, const QString &message)>;
    // A 401 first tries the refresh token once, then repeats the call (retry = false on the repeat).
    void request(const QByteArray &verb, const QString &path, const QJsonDocument &body,
                 Handler onOk, ErrorHandler onError = {}, bool retry = true);
    // Audiobookshelf 2.26+ access tokens expire; trade the refresh token for new ones.
    // done gets 200 (new tokens), 0 (server unreachable) or the server's error status.
    void refreshSession(std::function<void(int status)> done);
    void applyUser(const QVariantMap &user);
    void authorize();
    void setError(const QString &e);
    void setOnline(bool on);
    void saveSession() const;

    QNetworkAccessManager m_net;
    QString m_server, m_username, m_token, m_error;
    QString m_refresh;                                   // empty on servers older than 2.26
    QList<std::function<void(int)>> m_refreshWaiters;    // calls waiting on a refresh in flight
    QVariantList m_libraries, m_bookmarks, m_playlists;
    QVariantMap m_stats;
    QHash<QString, QVariantMap> m_progress;   // key: itemId or itemId/episodeId
    int m_pending = 0;
    bool m_online = true;
};
