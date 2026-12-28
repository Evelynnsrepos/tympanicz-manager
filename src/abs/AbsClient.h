// AbsClient: Audiobookshelf REST client. Handles login/token, libraries, items,
// personalized shelves, playback sessions and progress updates. Results arrive as
// QVariant maps/lists through signals so QML and other modules can use them directly.
#pragma once

#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QUrl>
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
    static constexpr const char *kAllDevices = "all my devices";   // newDeviceLogin for a key that is shared

    bool loggedIn() const { return !m_token.isEmpty(); }
    bool online() const { return m_online; }
    bool busy() const { return m_pending > 0; }
    QString serverUrl() const { return m_server; }
    QString username() const { return m_username; }
    bool isAdmin() const { return m_admin; }   // may add podcasts to the server
    QString token() const { return m_token; }
    // Which login this is, also while signed out of it. Empty before the first one.
    QString accountId() const { return m_server.isEmpty() ? QString() : m_server + '|' + m_username; }
    QString error() const { return m_error; }
    QVariantList libraries() const { return m_libraries; }

    // Progress for one item as last reported by the server (empty map if none).
    QVariantMap progressFor(const QString &itemId, const QString &episodeId = {}) const;

    Q_INVOKABLE void login(const QString &server, const QString &username, const QString &password);
    Q_INVOKABLE void logout();   // the user's choice, unlike dropLogin
    // A login of its own for another device: {server, username, token}. Without a token when the server gives none
    // (only administrators can make them); then the password has to be typed there. Empty when signed out.
    void newDeviceLogin(const QString &device, std::function<void(const QJsonObject &)> done);
    void useLogin(const QString &server, const QString &username, const QString &token);   // one of those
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
    QUrl trackUrl(const QString &sessionId, const QVariantMap &track) const;   // one of a playback session's audioTracks

    // Bookmarks (AbsLists.cpp) are stored on the server per user: [{libraryItemId, title, time, createdAt}]. Made
    // or removed offline they wait in QSettings until the server is back.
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
    // missed: the server didn't take it, so the listening time isn't counted there.
    void syncSession(const QString &sessionId, double currentTime, double timeListened, double duration, std::function<void()> missed = {});
    void closeSession(const QString &sessionId, double currentTime, double timeListened, double duration, std::function<void()> missed = {});
    static QJsonObject deviceInfo();
    // Raw GET for modules that need a private reply (e.g. downloads fetching item details).
    void getJson(const QString &path, std::function<void(const QJsonDocument &)> ok,
                 std::function<void(int status, const QString &message)> fail = {})
    {
        request("GET", path, {}, std::move(ok), std::move(fail));
    }
    void postJson(const QString &path, const QJsonDocument &body, std::function<void(const QJsonDocument &)> ok,
                  std::function<void(int status, const QString &message)> fail = {}, int timeoutMs = 20000)
    {
        request("POST", path, body, std::move(ok), std::move(fail), true, timeoutMs);
    }
    void patchJson(const QString &path, const QJsonDocument &body, std::function<void(const QJsonDocument &)> ok,
                   std::function<void(int status, const QString &message)> fail = {})
    {
        request("PATCH", path, body, std::move(ok), std::move(fail));
    }
    // Direct progress write, used for offline progress replay.
    // Re-reads one item's progress from the server (another device may have moved it), then
    // calls done, also when offline or on error so callers can always continue.
    void fetchProgress(const QString &itemId, const QString &episodeId, std::function<void()> done);
    void updateProgress(const QString &itemId, const QString &episodeId, const QVariantMap &progress,
                        std::function<void(int status)> done = {});   // 200 = saved, 0 = server not reached
    // Calls done with a token that has just worked, for addresses that carry it (mediaUrl).
    void freshToken(std::function<void()> done);

signals:
    void signedInWith(const QString &server, const QString &username, const QString &password);
    void signedOut();   // by the user
    void aboutToSwitch();   // the old account is still in place: last chance to save something to it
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
    void dropLogin();   // forgets this login, also when the server refused it
    using Handler = std::function<void(const QJsonDocument &doc)>;
    using ErrorHandler = std::function<void(int status, const QString &message)>;
    // A 401 first tries the refresh token once, then repeats the call (retry = false on the repeat).
    void request(const QByteArray &verb, const QString &path, const QJsonDocument &body,
                 Handler onOk, ErrorHandler onError = {}, bool retry = true, int timeoutMs = 20000);
    // Audiobookshelf 2.26+ access tokens expire; trade the refresh token for new ones.
    // done gets 200 (new tokens), 401 (refused: sign in again) or 0 (no usable answer).
    void refreshSession(std::function<void(int status)> done);
    void useAccount(const QString &server, const QString &username, const QString &token, const QString &refresh);
    void applyUser(const QVariantMap &user);
    void dropBookmark(const QString &itemId, double time);
    void setBookmark(const QString &itemId, double time, const QString &title, bool on);   // here, not on the server
    void keepBookmark(const QString &itemId, double time, const QString &title, bool on);  // for sendBookmarks()
    void applyKeptBookmarks();
    void sendBookmarks();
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
    QTimer m_retry{this};                         // looks for the server again while it can't be reached
    int m_pending = 0;
    int m_accountNr = 0;                      // goes up at every change of account, so late answers are known
    bool m_online = true, m_admin = false;
};
