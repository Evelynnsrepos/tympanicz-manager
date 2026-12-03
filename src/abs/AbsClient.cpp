// AbsClient implementation: request helper, auth flow, and the Audiobookshelf endpoints
// (/login, /api/authorize, /api/libraries, /api/items, playback sessions, /api/me/progress).
#include "AbsClient.h"
#include "core/HomeNetwork.h"
#include "core/SecretStore.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSettings>
#include <QSysInfo>
#include <algorithm>
#include <utility>

namespace {
// Keychain entry for one server login.
QString secretKey(const QString &server, const QString &username)
{
    return "abs:" + server + '|' + username;
}
QString refreshKey(const QString &server, const QString &username)
{
    return "absrefresh:" + server + '|' + username;
}

// Older builds kept tokens in QSettings. Move them into the keychain once, then drop them.
void migratePlaintextTokens()
{
    QSettings s;
    if (s.contains("abs/token")) {
        SecretStore::write(secretKey(s.value("abs/server").toString(), s.value("abs/username").toString()),
                           s.value("abs/token").toString());
        s.remove("abs/token");
    }
    QVariantList list = s.value("abs/accounts").toList();
    bool changed = false;
    for (QVariant &v : list) {
        QVariantMap a = v.toMap();
        if (!a.contains("token"))
            continue;
        SecretStore::write(secretKey(a.value("server").toString(), a.value("username").toString()),
                           a.take("token").toString());
        v = a;
        changed = true;
    }
    if (changed)
        s.setValue("abs/accounts", list);
}

QString progressKey(const QString &itemId, const QString &episodeId)
{
    return episodeId.isEmpty() ? itemId : itemId + '/' + episodeId;
}
}

AbsClient::AbsClient(QObject *parent) : QObject(parent) {}

void AbsClient::request(const QByteArray &verb, const QString &path, const QJsonDocument &body,
                        Handler onOk, ErrorHandler onError, bool retry)
{
    QNetworkRequest req(QUrl(m_server + path));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("x-return-tokens", "true");
    if (!m_token.isEmpty())
        req.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    req.setTransferTimeout(20000);

    QNetworkReply *reply = m_net.sendCustomRequest(req, verb, body.isNull() ? QByteArray() : body.toJson());
    ++m_pending;
    emit busyChanged();
    connect(reply, &QNetworkReply::finished, this, [=] {
        reply->deleteLater();
        --m_pending;
        emit busyChanged();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray data = reply->readAll();
        if (reply->error() == QNetworkReply::NoError) {
            setOnline(true);
            if (onOk)
                onOk(QJsonDocument::fromJson(data));
            return;
        }
        // status 0 means we never reached the server: treat as offline, not as an auth failure.
        if (status == 0)
            setOnline(false);
        const QString msg = data.isEmpty() ? reply->errorString() : QString::fromUtf8(data).left(200);
        if (status == 401 && retry && !m_refresh.isEmpty() && path != "/login") {
            refreshSession([=](int refreshStatus) {
                if (refreshStatus == 200)
                    request(verb, path, body, onOk, onError, false);
                else if (onError)   // 0 = server unreachable: stay signed in and offline
                    onError(refreshStatus == 0 ? 0 : 401, msg);
            });
            return;
        }
        if (onError)
            onError(status, msg);
        else
            setError(msg);
    });
}

void AbsClient::refreshSession(std::function<void(int status)> done)
{
    m_refreshWaiters.append(std::move(done));
    if (m_refreshWaiters.size() > 1)
        return;   // one refresh at a time; the others wait for its result
    QNetworkRequest req(QUrl(m_server + "/auth/refresh"));
    req.setRawHeader("x-refresh-token", m_refresh.toUtf8());
    req.setRawHeader("x-return-tokens", "true");
    req.setTransferTimeout(20000);
    QNetworkReply *reply = m_net.post(req, QByteArray());
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const QVariantMap user = QJsonDocument::fromJson(reply->readAll()).object().value("user").toObject().toVariantMap();
        const bool ok = reply->error() == QNetworkReply::NoError && !user.value("accessToken").toString().isEmpty();
        const int status = ok ? 200 : reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0)
            setOnline(false);
        if (ok) {
            m_token = user.value("accessToken").toString();
            if (!user.value("refreshToken").toString().isEmpty())
                m_refresh = user.value("refreshToken").toString();
            saveSession();
        }
        const auto waiters = std::exchange(m_refreshWaiters, {});
        for (const auto &w : waiters)
            w(status);
    });
}

void AbsClient::login(const QString &server, const QString &username, const QString &password)
{
    QString url = server.trimmed();
    while (url.endsWith('/'))
        url.chop(1);
    url = HomeNetwork::withScheme(url);   // LAN addresses typed without http:// stay plain http
    // Keep the current account usable if this login (e.g. adding a second account) fails.
    const QString prevServer = m_server, prevUser = m_username, prevToken = m_token, prevRefresh = m_refresh;
    m_server = url;
    m_token.clear();
    m_refresh.clear();
    setError({});

    const QJsonObject body{{"username", username}, {"password", password}};
    request("POST", "/login", QJsonDocument(body), [=](const QJsonDocument &doc) {
        m_username = username;
        applyUser(doc.object().value("user").toObject().toVariantMap());
        if (m_token.isEmpty()) {
            m_server = prevServer; m_username = prevUser; m_token = prevToken; m_refresh = prevRefresh;
            setError(tr("Server did not return a token"));
            return;
        }
        m_libraries.clear();
        saveSession();
        emit sessionChanged();
        fetchLibraries();
    }, [=](int status, const QString &msg) {
        m_server = prevServer; m_username = prevUser; m_token = prevToken; m_refresh = prevRefresh;
        setError(status == 401 ? tr("Wrong username or password")
                 : status == 0 ? tr("Could not reach %1").arg(url) : msg);
    });
}

void AbsClient::restoreSession()
{
    migratePlaintextTokens();
    QSettings s;
    m_server = s.value("abs/server").toString();
    m_username = s.value("abs/username").toString();
    m_token = m_server.isEmpty() ? QString() : SecretStore::read(secretKey(m_server, m_username));
    m_refresh = m_server.isEmpty() ? QString() : SecretStore::read(refreshKey(m_server, m_username));
    authorize();
}

QVariantList AbsClient::accounts() const
{
    QVariantList out;
    for (const QVariant &v : QSettings().value("abs/accounts").toList()) {
        QVariantMap a = v.toMap();
        a.insert("current", a.value("server") == m_server && a.value("username") == m_username && loggedIn());
        out.append(a);
    }
    return out;
}

void AbsClient::switchAccount(int index)
{
    const QVariantList list = QSettings().value("abs/accounts").toList();
    if (index < 0 || index >= list.size())
        return;
    const QVariantMap a = list[index].toMap();
    m_server = a.value("server").toString();
    m_username = a.value("username").toString();
    m_token = SecretStore::read(secretKey(m_server, m_username));
    m_refresh = SecretStore::read(refreshKey(m_server, m_username));
    m_libraries.clear();
    m_progress.clear();
    m_bookmarks.clear();
    emit librariesChanged();
    saveSession();
    authorize();
}

void AbsClient::authorize()
{
    if (m_token.isEmpty())
        return;
    emit sessionChanged();
    request("POST", "/api/authorize", {}, [=](const QJsonDocument &doc) {
        applyUser(doc.object().value("user").toObject().toVariantMap());
        fetchLibraries();
    }, [=](int status, const QString &) {
        if (status == 401)
            logout();
        // Offline: keep the token and run from local data until the server is back.
    });
}

void AbsClient::logout()
{
    if (!m_token.isEmpty() && m_online)
        request("POST", "/logout", {}, {}, [](int, const QString &) {});
    // Forget this account; fall back to another saved one if there is any.
    QSettings s;
    QVariantList list = s.value("abs/accounts").toList();
    list.removeIf([&](const QVariant &v) {
        return v.toMap().value("server") == m_server && v.toMap().value("username") == m_username;
    });
    s.setValue("abs/accounts", list);
    m_token.clear();
    m_refresh.clear();
    m_libraries.clear();
    m_progress.clear();
    m_bookmarks.clear();
    saveSession();
    emit librariesChanged();
    emit sessionChanged();
    if (!list.isEmpty())
        switchAccount(0);
}

void AbsClient::forgetAll()
{
    for (const QVariant &v : QSettings().value("abs/accounts").toList()) {
        const QString server = v.toMap().value("server").toString(), user = v.toMap().value("username").toString();
        SecretStore::remove(secretKey(server, user));
        SecretStore::remove(refreshKey(server, user));
    }
    SecretStore::remove(secretKey(m_server, m_username));
    SecretStore::remove(refreshKey(m_server, m_username));
    m_token.clear();
    m_refresh.clear();
    emit sessionChanged();
}

void AbsClient::applyUser(const QVariantMap &user)
{
    const QString access = user.value("accessToken").toString();
    if (!access.isEmpty() || !user.value("token").toString().isEmpty())
        m_token = access.isEmpty() ? user.value("token").toString() : access;
    if (!user.value("refreshToken").toString().isEmpty())
        m_refresh = user.value("refreshToken").toString();
    if (user.contains("username"))
        m_username = user.value("username").toString();
    m_bookmarks = user.value("bookmarks").toList();
    emit bookmarksChanged();
    m_progress.clear();
    for (const QVariant &v : user.value("mediaProgress").toList()) {
        const QVariantMap p = v.toMap();
        m_progress.insert(progressKey(p.value("libraryItemId").toString(), p.value("episodeId").toString()), p);
    }
    emit progressChanged();
}

QVariantMap AbsClient::progressFor(const QString &itemId, const QString &episodeId) const
{
    return m_progress.value(progressKey(itemId, episodeId));
}

void AbsClient::fetchLibraries()
{
    request("GET", "/api/libraries", {}, [=](const QJsonDocument &doc) {
        m_libraries = doc.object().value("libraries").toArray().toVariantList();
        emit librariesChanged();
    });
}

void AbsClient::fetchItems(const QString &libraryId)
{
    // ABS returns everything with limit=0; minified keeps payloads small for big libraries.
    request("GET", "/api/libraries/" + libraryId + "/items?limit=0&minified=1&sort=media.metadata.title",
            {}, [=](const QJsonDocument &doc) {
        emit itemsLoaded(libraryId, doc.object().value("results").toArray().toVariantList());
    });
}

void AbsClient::fetchShelves(const QString &libraryId)
{
    request("GET", "/api/libraries/" + libraryId + "/personalized?minified=1", {}, [=](const QJsonDocument &doc) {
        emit shelvesLoaded(libraryId, doc.array().toVariantList());
    });
}

void AbsClient::fetchItem(const QString &itemId)
{
    request("GET", "/api/items/" + itemId + "?expanded=1&include=progress", {}, [=](const QJsonDocument &doc) {
        emit itemLoaded(doc.object().toVariantMap());
    });
}

QString AbsClient::coverUrl(const QString &itemId) const
{
    if (m_server.isEmpty() || itemId.isEmpty())
        return {};
    return m_server + "/api/items/" + itemId + "/cover?width=400&token=" + m_token;
}

QString AbsClient::mediaUrl(const QString &contentUrl) const
{
    const QChar sep = contentUrl.contains('?') ? '&' : '?';
    return m_server + contentUrl + sep + "token=" + m_token;
}

QVariantList AbsClient::bookmarksFor(const QString &itemId) const
{
    QVariantList out;
    for (const QVariant &v : m_bookmarks)
        if (v.toMap().value("libraryItemId").toString() == itemId)
            out.append(v);
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("time").toDouble() < b.toMap().value("time").toDouble();
    });
    return out;
}

void AbsClient::addBookmark(const QString &itemId, double time, const QString &title)
{
    const QJsonObject body{{"time", int(time)}, {"title", title}};
    request("POST", "/api/me/item/" + itemId + "/bookmark", QJsonDocument(body), [=](const QJsonDocument &doc) {
        m_bookmarks.append(doc.object().toVariantMap());
        emit bookmarksChanged();
    });
}

void AbsClient::removeBookmark(const QString &itemId, double time)
{
    request("DELETE", "/api/me/item/" + itemId + "/bookmark/" + QString::number(int(time)), {},
            [=](const QJsonDocument &) {
        m_bookmarks.removeIf([&](const QVariant &v) {
            const QVariantMap b = v.toMap();
            return b.value("libraryItemId").toString() == itemId && int(b.value("time").toDouble()) == int(time);
        });
        emit bookmarksChanged();
    });
}

void AbsClient::startPlayback(const QString &itemId, const QString &episodeId)
{
    const QJsonObject device{{"clientName", "Tympanicz"}, {"clientVersion", "0.1.0"},
                             {"deviceName", QSysInfo::machineHostName()},
                             {"manufacturer", QSysInfo::productType()}, {"model", QSysInfo::prettyProductName()}};
    const QJsonObject body{{"deviceInfo", device}, {"forceDirectPlay", true}, {"forceTranscode", false},
                           {"supportedMimeTypes", QJsonArray{"audio/flac", "audio/mpeg", "audio/mp4", "audio/ogg",
                                                             "audio/aac", "audio/webm", "audio/x-m4b"}},
                           {"mediaPlayer", "qt"}};
    QString path = "/api/items/" + itemId + "/play";
    if (!episodeId.isEmpty())
        path += '/' + episodeId;
    request("POST", path, QJsonDocument(body), [=](const QJsonDocument &doc) {
        emit playbackStarted(doc.object().toVariantMap());
    }, [=](int, const QString &msg) { emit playbackFailed(msg); });
}

void AbsClient::syncSession(const QString &sessionId, double currentTime, double timeListened, double duration)
{
    const QJsonObject body{{"currentTime", currentTime}, {"timeListened", timeListened}, {"duration", duration}};
    request("POST", "/api/session/" + sessionId + "/sync", QJsonDocument(body), {}, [](int, const QString &) {});
}

void AbsClient::closeSession(const QString &sessionId, double currentTime, double timeListened, double duration)
{
    const QJsonObject body{{"currentTime", currentTime}, {"timeListened", timeListened}, {"duration", duration}};
    request("POST", "/api/session/" + sessionId + "/close", QJsonDocument(body), {}, [](int, const QString &) {});
}

void AbsClient::updateProgress(const QString &itemId, const QString &episodeId, const QVariantMap &progress,
                               std::function<void(bool)> done)
{
    QString path = "/api/me/progress/" + itemId;
    if (!episodeId.isEmpty())
        path += '/' + episodeId;
    request("PATCH", path, QJsonDocument(QJsonObject::fromVariantMap(progress)), [=](const QJsonDocument &) {
        QVariantMap merged = m_progress.value(progressKey(itemId, episodeId));
        merged.insert(progress);
        m_progress.insert(progressKey(itemId, episodeId), merged);
        emit progressChanged();
        if (done)
            done(true);
    }, [=](int, const QString &) {
        if (done)
            done(false);
    });
}

void AbsClient::fetchProgress(const QString &itemId, const QString &episodeId, std::function<void()> done)
{
    if (!loggedIn() || !m_online) {
        done();
        return;
    }
    QString path = "/api/me/progress/" + itemId;
    if (!episodeId.isEmpty())
        path += '/' + episodeId;
    request("GET", path, {}, [=](const QJsonDocument &doc) {
        if (doc.isObject()) {
            m_progress.insert(progressKey(itemId, episodeId), doc.object().toVariantMap());
            emit progressChanged();
        }
        done();
    }, [=](int, const QString &) { done(); });   // 404 = never started
}

void AbsClient::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit errorChanged();
}

void AbsClient::setOnline(bool on)
{
    if (on == m_online)
        return;
    m_online = on;
    emit onlineChanged();
}

void AbsClient::saveSession() const
{
    QSettings s;
    s.setValue("abs/server", m_server);
    s.setValue("abs/username", m_username);
    // Empty token (logout) deletes the keychain entry.
    SecretStore::write(secretKey(m_server, m_username), m_token);
    SecretStore::write(refreshKey(m_server, m_username), m_token.isEmpty() ? QString() : m_refresh);
    if (m_token.isEmpty())
        return;
    QVariantList list = s.value("abs/accounts").toList();
    const QVariantMap me{{"server", m_server}, {"username", m_username}};
    bool found = false;
    for (QVariant &v : list)
        if (v.toMap().value("server") == m_server && v.toMap().value("username") == m_username) {
            v = me;
            found = true;
        }
    if (!found)
        list.append(me);
    s.setValue("abs/accounts", list);
}
