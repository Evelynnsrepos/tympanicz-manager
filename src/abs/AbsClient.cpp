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
// The name of a key that several devices use (LoginVault), so none of them may take it back.
const QString kForAll = QString(": ") + AbsClient::kAllDevices;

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

// What a token says about itself (the middle part of a JWT). Empty for anything else.
QJsonObject contents(const QString &token)
{
    return QJsonDocument::fromJson(QByteArray::fromBase64(token.section('.', 1, 1).toLatin1(), QByteArray::Base64UrlEncoding)).object();
}

QString progressKey(const QString &itemId, const QString &episodeId)
{
    return episodeId.isEmpty() ? itemId : itemId + '/' + episodeId;
}
}

AbsClient::AbsClient(QObject *parent) : QObject(parent)
{
    m_retry.setObjectName("retry");
    m_retry.setInterval(30000);
    connect(&m_retry, &QTimer::timeout, this, &AbsClient::authorize);
}

void AbsClient::request(const QByteArray &verb, const QString &path, const QJsonDocument &body,
                        Handler onOk, ErrorHandler onError, bool retry, int timeoutMs)
{
    QNetworkRequest req(QUrl(m_server + path));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("x-return-tokens", "true");
    if (!m_token.isEmpty())
        req.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    req.setTransferTimeout(timeoutMs);

    QNetworkReply *reply = m_net.sendCustomRequest(req, verb, body.isNull() ? QByteArray() : body.toJson());
    ++m_pending;
    emit busyChanged();
    connect(reply, &QNetworkReply::finished, this, [=, account = m_accountNr] {
        reply->deleteLater();
        --m_pending;
        emit busyChanged();
        if (account != m_accountNr) {   // an answer for the account that was signed in before
            if (onError)
                onError(0, tr("You switched to another account"));
            return;
        }
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 502 && status <= 504)
            status = 0;   // a reverse proxy answering for a server that is down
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
        if (status == 401 && retry && !m_refresh.isEmpty()) {
            refreshSession([=](int refreshStatus) {
                if (refreshStatus == 200)
                    request(verb, path, body, onOk, onError, false, timeoutMs);
                else if (onError)   // 0 = no usable answer: stay signed in and offline
                    onError(refreshStatus, msg);
                else
                    setError(msg);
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
    connect(reply, &QNetworkReply::finished, this, [this, reply, account = m_accountNr, server = m_server, user = m_username] {
        reply->deleteLater();
        const QVariantMap got = QJsonDocument::fromJson(reply->readAll()).object().value("user").toObject().toVariantMap();
        const QString access = got.value("accessToken").toString(), refresh = got.value("refreshToken").toString();
        const bool ok = reply->error() == QNetworkReply::NoError && !access.isEmpty();
        if (account != m_accountNr) {
            // Switched away meanwhile. The old refresh token is used up, so that account still needs the new ones.
            const QVariantList list = QSettings().value("abs/accounts").toList();
            if (ok && list.contains(QVariantMap{{"server", server}, {"username", user}})) {
                SecretStore::write(secretKey(server, user), access);
                if (!refresh.isEmpty())
                    SecretStore::write(refreshKey(server, user), refresh);
            }
            return;
        }
        // Only a clear "no" ends the login. A proxy error, a rate limit or a wifi sign-in page does not.
        const bool refused = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 401;
        const int status = ok ? 200 : refused ? 401 : 0;
        if (status == 0)
            setOnline(false);
        if (ok) {
            m_token = access;
            if (!refresh.isEmpty())
                m_refresh = refresh;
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
    setError({});

    // Not through request(): the current account stays in use until this login (say, a second account) works.
    QNetworkRequest req(QUrl(url + "/login"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("x-return-tokens", "true");
    req.setTransferTimeout(20000);
    const QJsonObject body{{"username", username}, {"password", password}};
    QNetworkReply *reply = m_net.post(req, QJsonDocument(body).toJson());
    ++m_pending;
    emit busyChanged();
    connect(reply, &QNetworkReply::finished, this, [=] {
        reply->deleteLater();
        --m_pending;
        emit busyChanged();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            setError(status == 401 ? tr("Wrong username or password")
                     : status == 0 ? tr("Could not reach %1").arg(url)
                     : data.isEmpty() ? reply->errorString() : QString::fromUtf8(data).left(200));
            return;
        }
        const QVariantMap user = QJsonDocument::fromJson(data).object().value("user").toObject().toVariantMap();
        if (user.value("accessToken").toString().isEmpty() && user.value("token").toString().isEmpty()) {
            setError(tr("Server did not return a token"));
            return;
        }
        useAccount(url, user.value("username", username).toString(), {}, {});
        applyUser(user);
        saveSession();
        emit sessionChanged();
        setOnline(true);
        fetchLibraries();
        emit signedInWith(m_server, m_username, password);
    });
}

void AbsClient::useAccount(const QString &server, const QString &username, const QString &token, const QString &refresh)
{
    if (server != m_server || username != m_username)
        emit aboutToSwitch();
    ++m_accountNr;
    // Calls waiting for a new token of the old account can't be repeated any more.
    for (const auto &waiting : std::exchange(m_refreshWaiters, {}))
        waiting(0);
    m_server = server;
    m_username = username;
    m_token = token;
    m_refresh = refresh;
    m_admin = false;
    m_libraries.clear();
    m_progress.clear();
    m_bookmarks.clear();
    m_playlists.clear();
    m_stats.clear();
    emit playlistsChanged();
    emit statsChanged();
}

void AbsClient::restoreSession()
{
    migratePlaintextTokens();
    QSettings s;
    m_server = s.value("abs/server").toString();
    m_username = s.value("abs/username").toString();
    m_token = m_server.isEmpty() ? QString() : SecretStore::read(secretKey(m_server, m_username));
    m_refresh = m_server.isEmpty() ? QString() : SecretStore::read(refreshKey(m_server, m_username));
    if (loggedIn())
        emit sessionChanged();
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
    const QString server = a.value("server").toString(), user = a.value("username").toString();
    useAccount(server, user, SecretStore::read(secretKey(server, user)), SecretStore::read(refreshKey(server, user)));
    emit librariesChanged();
    saveSession();
    emit sessionChanged();
    authorize();
}

void AbsClient::authorize()
{
    if (m_token.isEmpty()) {
        m_retry.stop();
        return;
    }
    request("POST", "/api/authorize", {}, [=](const QJsonDocument &doc) {
        const QVariantMap user = doc.object().value("user").toObject().toVariantMap();
        if (user.isEmpty()) {   // something else answered, such as a wifi sign-in page
            setOnline(false);
            return;
        }
        applyUser(user);
        fetchLibraries();
    }, [=](int status, const QString &) {
        if (status == 401)
            dropLogin();
        // Offline: keep the token and run from local data until the server is back.
    });
}

void AbsClient::logout()
{
    emit signedOut();
    dropLogin();
}

void AbsClient::dropLogin()
{
    if (!m_token.isEmpty() && m_online) {
        QNetworkRequest req(QUrl(m_server + "/logout"));
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        req.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
        if (!m_refresh.isEmpty())
            req.setRawHeader("x-refresh-token", m_refresh.toUtf8());   // without it the login stays valid there
        req.setTransferTimeout(20000);
        QNetworkReply *reply = m_net.post(req, QByteArray("{}"));
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    }
    // A login that came from another device is a key of its own there: take it back.
    const QJsonObject key = contents(m_token);
    if (key.value("type") == "api" && m_online && !key.value("name").toString().endsWith(kForAll))
        request("DELETE", "/api/api-keys/" + key.value("keyId").toString(), {}, {}, [](int, const QString &) {});
    // Forget this account; fall back to another saved one if there is any.
    QSettings s;
    QVariantList list = s.value("abs/accounts").toList();
    list.removeIf([&](const QVariant &v) {
        return v.toMap().value("server") == m_server && v.toMap().value("username") == m_username;
    });
    s.setValue("abs/accounts", list);
    useAccount(m_server, m_username, {}, {});
    saveSession();
    emit librariesChanged();
    emit sessionChanged();
    if (!list.isEmpty())
        switchAccount(0);
}

// Audiobookshelf changes the refresh token at every use, so two devices with the same one would sign each other out.
void AbsClient::newDeviceLogin(const QString &device, std::function<void(const QJsonObject &)> done)
{
    const QJsonObject login{{"server", m_server}, {"username", m_username}};
    const auto with = [login](const QString &token) {
        QJsonObject l = login;
        l.insert("token", token);
        return l;
    };
    if (!loggedIn())
        return done({});
    if (contents(m_token).value("type").toString().isEmpty())
        return done(with(m_token));   // servers before 2.26: one lasting token for all devices
    const auto without = [=](int, const QString &) { done(login); };
    getJson("/api/me", [=](const QJsonDocument &me) {
        postJson("/api/api-keys", QJsonDocument(QJsonObject{{"name", "Tympanicz: " + device}, {"userId", me.object().value("id")}, {"isActive", true}}),
                 [=](const QJsonDocument &made) { done(with(made.object().value("apiKey").toObject().value("apiKey").toString())); }, without);
    }, without);
}

void AbsClient::useLogin(const QString &server, const QString &username, const QString &token)
{
    useAccount(server, username, token, {});
    saveSession();
    emit librariesChanged();
    emit sessionChanged();
    authorize();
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
    if (!access.isEmpty())
        m_token = access;
    else if (m_token.isEmpty())   // from an old server at sign-in; later it must not replace a key from newDeviceLogin
        m_token = user.value("token").toString();
    if (!user.value("refreshToken").toString().isEmpty())
        m_refresh = user.value("refreshToken").toString();
    if (user.contains("username"))
        m_username = user.value("username").toString();
    m_admin = user.value("type") == "root" || user.value("type") == "admin";
    m_bookmarks = user.value("bookmarks").toList();
    applyKeptBookmarks();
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
        m_retry.stop();
        m_libraries = doc.object().value("libraries").toArray().toVariantList();
        emit librariesChanged();
        sendBookmarks();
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
    // Servers with expiring tokens show covers without one. Leaving it out keeps the address, and so the image
    // cache, the same when the token changes.
    return m_server + "/api/items/" + itemId + "/cover?width=400" + (m_refresh.isEmpty() ? "&token=" + m_token : QString());
}

QString AbsClient::mediaUrl(const QString &contentUrl) const
{
    const QChar sep = contentUrl.contains('?') ? '&' : '?';
    return m_server + contentUrl + sep + "token=" + m_token;
}

QUrl AbsClient::trackUrl(const QString &sessionId, const QVariantMap &track) const
{
    // The token in a mediaUrl can expire in the middle of a book. Servers where it does have session addresses.
    if (m_refresh.isEmpty())
        return QUrl(mediaUrl(track.value("contentUrl").toString()));
    return QUrl(m_server + "/public/session/" + sessionId + "/track/" + track.value("index").toString());
}

QJsonObject AbsClient::deviceInfo()
{
    return {{"clientName", "Tympanicz"}, {"clientVersion", "0.1.0"}, {"deviceName", QSysInfo::machineHostName()},
            {"manufacturer", QSysInfo::productType()}, {"model", QSysInfo::prettyProductName()}};
}

void AbsClient::startPlayback(const QString &itemId, const QString &episodeId)
{
    const QJsonObject body{{"deviceInfo", deviceInfo()}, {"forceDirectPlay", true}, {"forceTranscode", false},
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

void AbsClient::syncSession(const QString &sessionId, double currentTime, double timeListened, double duration, std::function<void()> missed)
{
    const QJsonObject body{{"currentTime", currentTime}, {"timeListened", timeListened}, {"duration", duration}};
    request("POST", "/api/session/" + sessionId + "/sync", QJsonDocument(body), {}, [=](int, const QString &) {
        if (missed)
            missed();
    });
}

void AbsClient::closeSession(const QString &sessionId, double currentTime, double timeListened, double duration, std::function<void()> missed)
{
    const QJsonObject body{{"currentTime", currentTime}, {"timeListened", timeListened}, {"duration", duration}};
    request("POST", "/api/session/" + sessionId + "/close", QJsonDocument(body), {}, [=](int, const QString &) {
        if (missed)
            missed();
    });
}

void AbsClient::updateProgress(const QString &itemId, const QString &episodeId, const QVariantMap &progress,
                               std::function<void(int)> done)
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
            done(200);
    }, [=](int status, const QString &) {
        if (done)
            done(status);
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

void AbsClient::freshToken(std::function<void()> done)
{
    if (!loggedIn() || m_refresh.isEmpty())
        done();
    else   // any call that needs a login gets a new token when the old one has expired
        request("GET", "/api/libraries", {}, [=](const QJsonDocument &) { done(); }, [=](int, const QString &) { done(); });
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
    if (!on)
        m_retry.start();   // until the libraries load again
    else
        sendBookmarks();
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
