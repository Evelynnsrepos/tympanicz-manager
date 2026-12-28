// SyncClient implementation: HTTP calls to tympanicz-sync, the pull-then-push sync round,
// and the small state file (<AppData>/sync-state.json) that remembers what was synced.
#include "account/SyncClient.h"
#include "account/LocalDocs.h"
#include "account/Profile.h"
#include "core/HomeNetwork.h"
#include "core/SecretStore.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QNetworkReply>
#include <QPasswordDigestor>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>
#include <memory>

namespace {
QString stateFile() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/sync-state.json"; }
QString secretKey(const QString &server, const QString &user) { return "sync:" + server + '|' + user; }
QString vaultName(const QString &server, const QString &user) { return "vault:" + server + '|' + user; }
qint64 now() { return QDateTime::currentMSecsSinceEpoch(); }
}

SyncClient::SyncClient(Profile *profile, QObject *parent) : QObject(parent), m_profile(profile)
{
    QSettings s;
    m_server = s.value("sync/server").toString();
    m_username = s.value("sync/username").toString();
    if (!m_server.isEmpty()) {
        m_token = SecretStore::read(secretKey(m_server, m_username));
        m_vaultKey = QByteArray::fromBase64(SecretStore::read(vaultName(m_server, m_username)).toLatin1());
    }
    loadState();
    m_timer.setInterval(60 * 1000);
    m_soon.setSingleShot(true);
    m_soon.setInterval(3000);
    connect(&m_soon, &QTimer::timeout, this, [this] { m_busy ? m_soon.start() : syncNow(); });
    connect(&m_timer, &QTimer::timeout, this, &SyncClient::syncNow);
    if (linked()) {
        m_timer.start();
        QTimer::singleShot(2000, this, &SyncClient::syncNow);
    }
}

SyncClient::~SyncClient()
{
    if (m_deriving)
        m_deriving->wait();
}

bool SyncClient::acceptableUrl(const QString &url)
{
    const QUrl u(url);
    if (!u.isValid() || u.host().isEmpty())
        return false;
    if (u.scheme() == "https")
        return true;
    if (u.scheme() != "http")
        return false;
    return HomeNetwork::isHomeHost(u.host());
}

QNetworkReply *SyncClient::request(const QByteArray &verb, const QString &path, const QJsonObject &body, int timeoutMs, Done done)
{
    QNetworkRequest req(QUrl(m_server + "/api/v1" + path));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(timeoutMs);
    if (!m_token.isEmpty())
        req.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    const QByteArray data = body.isEmpty() ? QByteArray() : QJsonDocument(body).toJson(QJsonDocument::Compact);
    QNetworkReply *reply = m_net.sendCustomRequest(req, verb, data);
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        done(status, status ? QJsonDocument::fromJson(reply->readAll()).object() : QJsonObject{{"error", reply->errorString()}});
    });
    return reply;
}

void SyncClient::call(const QByteArray &verb, const QString &path, const QJsonObject &body, Done done)
{
    setBusy(true);
    request(verb, path, body, 30000, [this, done](int status, const QJsonObject &json) {
        setBusy(false);
        if (status == 0)
            setStatus(tr("Can't reach %1: %2").arg(m_server, json.value("error").toString()));
        else if (status >= 400 && !json.value("error").toString().isEmpty())
            setStatus(json.value("error").toString());
        if (status == 401 && linked() && !m_username.isEmpty()) {
            setStatus(tr("The sync server signed this device out. Sign in again."));
            forgetSecrets();
            m_token.clear();
            emit linkedChanged();
        }
        done(status, json);
    });
}

void SyncClient::linkProfile(const QString &server, const QString &invite, const QString &username,
                             const QString &password)
{
    const QString base = HomeNetwork::withScheme(server.trimmed().chopped(server.trimmed().endsWith('/') ? 1 : 0));
    if (!acceptableUrl(base))
        return setStatus(tr("Use an https:// address (plain http only works inside your home network)."));
    const qint64 at = now();
    const QMap<QString, QJsonValue> local = LocalDocs::collect();
    QJsonArray docs;
    for (auto it = local.cbegin(); it != local.cend(); ++it)
        docs.append(QJsonObject{{"key", it.key()}, {"value", it.value()}, {"updatedAt", at}});
    m_server = base;
    m_token.clear();
    call("POST", "/link", {{"invite", invite}, {"profileId", m_profile->id()}, {"username", username},
                           {"password", password}, {"docs", docs}},
         [this, base, local, at, password](int status, const QJsonObject &reply) {
        if (status != 200)
            return;
        m_known = {};
        for (auto it = local.cbegin(); it != local.cend(); ++it)
            m_known.insert(it.key(), QJsonObject{{"fp", LocalDocs::fingerprint(it.value())}, {"at", at}});
        adopt(base, reply, false);
        QStringList taken;
        for (const QJsonValue &v : reply.value("taken").toArray())
            taken.append(v.toString());
        emit loginsGiven(reply.value("logins").toObject(), taken);
        emit passwordGiven();
        makeVaultKey(password);
    });
}

void SyncClient::signIn(const QString &server, const QString &username, const QString &password)
{
    const QString base = HomeNetwork::withScheme(server.trimmed().chopped(server.trimmed().endsWith('/') ? 1 : 0));
    if (!acceptableUrl(base))
        return setStatus(tr("Use an https:// address (plain http only works inside your home network)."));
    m_server = base;
    m_token.clear();
    call("POST", "/login", {{"username", username}, {"password", password}},
         [this, base, password](int status, const QJsonObject &reply) {
        if (status != 200)
            return;
        m_known = {};
        adopt(base, reply, true);
        emit passwordGiven();
        makeVaultKey(password);
    });
}

void SyncClient::openVault(const QString &password)
{
    if (!linked() || m_deriving)
        return;
    // Not through call(): a typing mistake must not sign this device out.
    request("POST", "/login", {{"username", m_username}, {"password", password}}, 30000, [this, password](int status, const QJsonObject &reply) {
        if (status != 200)
            return setStatus(status ? reply.value("error").toString() : tr("Can't reach %1: %2").arg(m_server, reply.value("error").toString()));
        request("POST", "/logout", {}, 15000, [](int, const QJsonObject &) {});   // the login from before; the new one takes its place
        m_token = reply.value("token").toString();
        SecretStore::write(secretKey(m_server, m_username), m_token);
        emit linkedChanged();
        emit passwordGiven();
        makeVaultKey(password);
    });
}

// Slow on purpose, so that a stolen database can't be tried against many passwords; hence not on the UI thread.
void SyncClient::makeVaultKey(const QString &password)
{
    if (m_deriving)
        return;
    const auto key = std::make_shared<QByteArray>();
    const QString token = m_token;
    m_deriving = QThread::create([key, password, salt = "tympanicz-vault-1" + m_profile->id().toUtf8()] {
        *key = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(), salt, 600000, 32);
    });
    connect(m_deriving, &QThread::finished, this, [this, key, token] {
        m_deriving->deleteLater();
        m_deriving = nullptr;
        if (m_token == token && linked())   // still the same login
            setVaultKey(*key);
    });
    m_deriving->start();
}

void SyncClient::setVaultKey(const QByteArray &key)
{
    m_vaultKey = key;
    SecretStore::write(vaultName(m_server, m_username), QString::fromLatin1(key.toBase64()));
    emit vaultChanged();
    syncNow();
}

void SyncClient::newDeviceLogin(std::function<void(const QJsonObject &)> done)
{
    if (!linked())
        return done({});
    request("POST", "/session", {}, 15000, [done, login = QJsonObject{{"server", m_server}, {"username", m_username}, {"vault", QString::fromLatin1(m_vaultKey.toBase64())}}](int status, const QJsonObject &reply) {
        QJsonObject l = login;
        if (status == 200)
            for (const QString key : {"token", "accountId"})
                l.insert(key, reply.value(key));
        done(l);
    });
}

void SyncClient::useLogin(const QJsonObject &login)
{
    const QString server = login.value("server").toString();
    if (!acceptableUrl(server))
        return;
    if (linked())
        unlink();
    m_known = {};
    adopt(server, login, true);
    if (const QByteArray key = QByteArray::fromBase64(login.value("vault").toString().toLatin1()); key.size() == 32)
        setVaultKey(key);
}

void SyncClient::adopt(const QString &server, const QJsonObject &reply, bool firstSyncFromServer)
{
    m_server = server;
    m_username = reply.value("username").toString();
    m_token = reply.value("token").toString();
    m_profile->adoptId(reply.value("accountId").toString());   // same account on every device
    m_since = 0;
    m_serverWins = firstSyncFromServer;
    QSettings s;
    s.setValue("sync/server", m_server);
    s.setValue("sync/username", m_username);
    SecretStore::write(secretKey(m_server, m_username), m_token);
    saveState();
    m_timer.start();
    emit linkedChanged();
    syncNow();
}

void SyncClient::syncNow()
{
    if (linked() && !m_busy)
        pullThenPush();
}

void SyncClient::setFast(const QString &who, bool on)
{
    m_hurried.removeAll(who);
    if (on)
        m_hurried.append(who);
    const int every = m_hurried.isEmpty() ? 60000 : 15000;
    if (m_timer.interval() != every)
        m_timer.setInterval(every);
}

void SyncClient::syncSoon()
{
    if (linked() && !m_soon.isActive())
        m_soon.start();
}

void SyncClient::pullThenPush()
{
    call("GET", "/sync?since=" + QString::number(m_since), {}, [this](int status, const QJsonObject &reply) {
        if (status != 200)
            return;
        // What changed here since the last sync (edited, added or removed).
        const QMap<QString, QJsonValue> local = LocalDocs::collect();
        QSet<QString> changed;
        QSet<QString> keys(local.keyBegin(), local.keyEnd());
        for (const QString &k : m_known.keys())
            if (LocalDocs::syncable(k))   // one that stopped syncing here isn't deleted for the others
                keys.insert(k);
        for (const QString &k : keys)
            if (LocalDocs::fingerprint(local.value(k, QJsonValue::Undefined)) != m_known.value(k).toObject().value("fp").toString())
                changed.insert(k);

        QStringList written;
        for (const QJsonValue &v : reply.value("docs").toArray()) {
            const QJsonObject d = v.toObject();
            const QString k = d.value("key").toString();
            m_since = qMax(m_since, d.value("changed").toInteger());
            if (!LocalDocs::syncable(k))
                continue;
            const qint64 at = d.value("updatedAt").toInteger();
            // Normal rounds: skip what we already have, and keep local edits made since then.
            // A queue is one moment, not an edit: the later one counts, whoever connects first.
            const bool later = k.startsWith("queue/") && d.value("value")["at"].toInteger() > local.value(k)["at"].toInteger();
            if (!m_serverWins && (at <= m_known.value(k).toObject().value("at").toInteger() || (changed.contains(k) && !later)))
                continue;
            LocalDocs::write(k, d.value("value"), d.value("deleted").toBool());
            m_known.insert(k, QJsonObject{{"fp", LocalDocs::fingerprint(LocalDocs::read(k))}, {"at", at}});
            changed.remove(k);
            written.append(k);
        }
        if (m_serverWins) {   // first sign-in: only upload what the server doesn't have yet
            QSet<QString> localOnly;
            for (const QString &k : changed)
                if (!m_known.contains(k))
                    localOnly.insert(k);
            changed = localOnly;
            m_serverWins = false;
        }
        if (!written.isEmpty())
            emit applied(written);
        push(changed);
    });
}

void SyncClient::push(QSet<QString> changed)
{
    const auto finish = [this] {
        saveState();
        m_lastSync = QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat);
        setStatus(tr("Synced"));
        m_lastSyncAt = now();
        emit synced();
    };
    if (changed.isEmpty())
        return finish();
    const qint64 at = now();
    QJsonArray docs;
    QJsonObject sent;
    for (const QString &k : changed) {
        const QJsonValue v = LocalDocs::read(k);
        docs.append(QJsonObject{{"key", k}, {"value", v.isUndefined() ? QJsonValue() : v},
                                {"updatedAt", at}, {"deleted", v.isUndefined()}});
        sent.insert(k, QJsonObject{{"fp", LocalDocs::fingerprint(v)}, {"at", at}});
    }
    call("PUT", "/sync", {{"docs", docs}}, [this, sent, finish](int status, const QJsonObject &) {
        if (status != 200)
            return;
        for (auto it = sent.begin(); it != sent.end(); ++it)
            m_known.insert(it.key(), it.value());
        finish();
    });
}

void SyncClient::unlink()
{
    if (linked())
        call("POST", "/logout", {}, [](int, const QJsonObject &) {});
    forgetSecrets();
    m_token.clear();
    m_vaultKey.clear();
    for (const QString &f : LocalDocs::files("login"))   // of no use without the key, and not for the next account here
        LocalDocs::write("login/" + f, {}, true);
    m_known = {};
    m_since = 0;
    QSettings().remove("sync");
    QFile::remove(stateFile());
    m_timer.stop();
    setStatus(tr("Not synced. Your data stays on this device."));
    emit linkedChanged();
}

void SyncClient::exportServerData(const QUrl &file)
{
    call("GET", "/export", {}, [this, file](int status, const QJsonObject &reply) {
        if (status != 200)
            return;
        QSaveFile out(file.isLocalFile() ? file.toLocalFile() : file.toString());
        const bool ok = out.open(QIODevice::WriteOnly) && out.write(QJsonDocument(reply).toJson()) >= 0 && out.commit();
        setStatus(ok ? tr("Server data exported to %1").arg(out.fileName()) : tr("Export failed: %1").arg(out.errorString()));
    });
}

void SyncClient::deleteServerAccount(const QString &password)
{
    call("DELETE", "/account", {{"password", password}}, [this](int status, const QJsonObject &) {
        if (status != 204)
            return;
        m_token.clear();   // the server already dropped every session
        unlink();
        setStatus(tr("Your account and all its data were deleted from the server."));
    });
}

void SyncClient::forgetSecrets()
{
    if (m_server.isEmpty())
        return;
    SecretStore::remove(secretKey(m_server, m_username));
    SecretStore::remove(vaultName(m_server, m_username));
}

void SyncClient::loadState()
{
    QFile f(stateFile());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    m_since = o.value("since").toInteger();
    m_known = o.value("known").toObject();
    m_serverWins = o.value("serverWins").toBool();
}

void SyncClient::saveState() const
{
    QSaveFile f(stateFile());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{"since", m_since}, {"known", m_known}, {"serverWins", m_serverWins}}).toJson());
        f.commit();
    }
}

void SyncClient::setStatus(const QString &s)
{
    m_status = s;
    emit statusChanged();
}

void SyncClient::setBusy(bool b)
{
    if (b == m_busy)
        return;
    m_busy = b;
    emit busyChanged();
}
