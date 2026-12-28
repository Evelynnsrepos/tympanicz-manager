// LoginVault implementation. A box is base64 of nonce (16), encrypted JSON and HMAC (32), with keys of its own per box
// and service, from the same HMAC-SHA256 building blocks as SecretChannel.
#include "transfer/LoginVault.h"
#include "abs/AbsClient.h"
#include "account/LocalDocs.h"
#include "account/SyncClient.h"
#include "sources/FetchClient.h"
#include "sources/NavidromeSource.h"
#include "transfer/SecretChannel.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSettings>
#include <QUrl>
#include <utility>

namespace {
constexpr int kNonce = 16, kMac = 32;
const QStringList kServices{"abs", "music", "fetch"};

QString docOf(const QString &service) { return "login/" + service + ".json"; }
QByteArray boxOf(const QString &service) { return LocalDocs::read(docOf(service))["box"].toString().toLatin1(); }
bool thisMachine(const QString &host) { return host == "localhost" || QHostAddress(host).isLoopback(); }

QString nameOf(const QString &service)
{
    return service == "abs" ? "Audiobookshelf" : service == "music" ? LoginVault::tr("Music server") : LoginVault::tr("Get music");
}
}

QByteArray LoginVault::seal(const QByteArray &key, const QString &service, const QJsonObject &login)
{
    QByteArray nonce(kNonce, Qt::Uninitialized);
    QRandomGenerator::system()->fillRange(reinterpret_cast<quint32 *>(nonce.data()), kNonce / 4);
    const QByteArray label = service.toUtf8() + nonce;
    const QByteArray data = nonce + SecretChannel::scramble(SecretChannel::mac(key, "hide " + label), 0, QJsonDocument(login).toJson(QJsonDocument::Compact));
    return (data + SecretChannel::mac(SecretChannel::mac(key, "prove " + label), data)).toBase64();
}

QJsonObject LoginVault::open(const QByteArray &key, const QString &service, const QByteArray &box)
{
    const QByteArray all = QByteArray::fromBase64(box);
    if (key.isEmpty() || all.size() <= kNonce + kMac)
        return {};
    const QByteArray data = all.chopped(kMac), label = service.toUtf8() + data.left(kNonce);
    if (!SecretChannel::same(all.right(kMac), SecretChannel::mac(SecretChannel::mac(key, "prove " + label), data)))
        return {};
    return QJsonDocument::fromJson(SecretChannel::scramble(SecretChannel::mac(key, "hide " + label), 0, data.mid(kNonce))).object();
}

QString LoginVault::addressHere(const QString &server, const QString &syncThen, const QString &syncNow)
{
    QUrl url(server);
    const QUrl then(syncThen), now(syncNow);
    if (url.host() != then.host() && !thisMachine(url.host()))
        return server;   // on another machine
    if (url.host() == now.host() && then.port() == now.port())
        return server;
    if (url.port() < 0 || then.port() < 0 || now.port() < 0)
        return server;   // behind a web server with names of its own
    url.setScheme(now.scheme());
    url.setHost(now.host());
    url.setPort(url.port() + now.port() - then.port());
    return url.toString();
}

LoginVault::LoginVault(AbsClient *abs, NavidromeSource *music, FetchClient *fetch, SyncClient *sync, QObject *parent)
    : QObject(parent), m_abs(abs), m_music(music), m_fetch(fetch), m_sync(sync), m_hadMusic(music->signedIn()), m_hadFetch(fetch->configured())
{
    connect(abs, &AbsClient::signedInWith, this, [this](const QString &server, const QString &username, const QString &password) {
        signedOutHere("abs", false);
        const QJsonObject login{{"server", server}, {"username", username}, {"password", password}}, before = read("abs");
        // A second account on this device doesn't replace the first one for new devices.
        if (m_abs->accounts().size() < 2 || before.isEmpty() || before.value("username") == username)
            keep("abs", login);
        if (server == m_used.value("server").toString() && password == m_used.value("password").toString())
            emit signedIn();
        m_used = {};
    });
    connect(abs, &AbsClient::signedOut, this, [this] { signedOutHere("abs", true); });
    connect(music, &NavidromeSource::accountChanged, this, [this] {
        if (m_music->signedIn())
            keep("music", m_music->login());
        if (m_music->signedIn() != m_hadMusic)
            signedOutHere("music", m_hadMusic);
        m_hadMusic = m_music->signedIn();
    });
    connect(fetch, &FetchClient::configChanged, this, [this] {
        if (m_fetch->configured())
            keep("fetch", {{"server", m_fetch->serverUrl()}, {"token", m_fetch->token()}});
        if (m_fetch->configured() != m_hadFetch)
            signedOutHere("fetch", m_hadFetch);
        m_hadFetch = m_fetch->configured();
    });
    connect(sync, &SyncClient::loginsGiven, this, [this](const QJsonObject &logins, const QStringList &taken) {
        for (const QString &service : kServices) {
            QJsonObject l = logins.value(service).toObject();
            if (l.isEmpty())
                continue;
            if (service == "music") {   // the app only ever keeps these two, not the password
                const QString salt = QString::number(QRandomGenerator::system()->generate64(), 36);
                l.insert("salt", salt);
                l.insert("token", NavidromeSource::tokenFor(l.take("password").toString(), salt));
            }
            l.insert("sync", "http://localhost:8787");   // the server names its neighbours the way it sees them
            m_waiting.insert(service, l);
        }
        m_note = taken.isEmpty() ? QString()
               : tr("%1 has somebody called %2 already, with another password. Sign in there once yourself; your other devices then get that login too.")
                     .arg(taken.join(tr(" and ")), m_sync->username());
        emit changed();
    });
    connect(sync, &SyncClient::passwordGiven, this, [this] {
        QSettings().remove("logins/signedOut");   // a fresh start here: take everything
        m_tried.clear();
    });
    connect(sync, &SyncClient::vaultChanged, this, &LoginVault::changed);
    connect(sync, &SyncClient::linkedChanged, this, [this] {
        if (!m_sync->linked())
            m_note.clear();
        emit changed();
    });
    connect(sync, &SyncClient::synced, this, &LoginVault::round);
}

QStringList LoginVault::saved() const
{
    QStringList out;
    for (const QString &service : kServices)
        if (!read(service).isEmpty())
            out.append(nameOf(service));
    return out;
}

QJsonObject LoginVault::read(const QString &service) const { return open(m_sync->vaultKey(), service, boxOf(service)); }

bool LoginVault::has(const QString &service) const
{
    return service == "abs" ? m_abs->loggedIn() : service == "music" ? m_music->signedIn() : m_fetch->configured();
}

void LoginVault::signedOutHere(const QString &service, bool out)
{
    QSettings s;
    QStringList list = s.value("logins/signedOut").toStringList();
    list.removeAll(service);
    if (out)
        list.append(service);
    list.isEmpty() ? s.remove("logins/signedOut") : s.setValue("logins/signedOut", list);
}

void LoginVault::keep(const QString &service, QJsonObject login)
{
    if (!m_sync->vaultOpen()) {
        m_waiting.insert(service, login);
        return;
    }
    if (!login.contains("sync"))
        login.insert("sync", m_sync->server());
    // The same login under this device's address isn't news.
    QJsonObject before = read(service);
    before.insert("server", addressHere(before.value("server").toString(), before.value("sync").toString(), m_sync->server()));
    before.insert("sync", login.value("sync"));
    if (before == login)
        return;
    const QByteArray box = seal(m_sync->vaultKey(), service, login);
    LocalDocs::write(docOf(service), QJsonObject{{"box", QString::fromLatin1(box)}}, false);
    m_sync->syncSoon();
    emit changed();
}

void LoginVault::round()
{
    if (!m_sync->vaultOpen())
        return;
    const auto waiting = std::exchange(m_waiting, {});
    for (auto it = waiting.cbegin(); it != waiting.cend(); ++it)
        keep(it.key(), it.value());
    const QStringList out = QSettings().value("logins/signedOut").toStringList();
    for (const QString &service : kServices)
        if (!has(service) && !out.contains(service))
            use(service);
    fill();
    emit changed();   // another device may have added one
}

// shortcut: one try per login and start, also when its server was only out of reach; try again on "online" if that bothers someone.
void LoginVault::use(const QString &service)
{
    const QByteArray box = boxOf(service);
    QJsonObject login = open(m_sync->vaultKey(), service, box);
    if (login.isEmpty() || m_tried.contains(box))
        return;
    m_tried.insert(box);
    login.insert("server", addressHere(login.value("server").toString(), login.value("sync").toString(), m_sync->server()));
    const QString server = login.value("server").toString(), username = login.value("username").toString();
    if (service == "music")
        return m_music->useLogin(login);
    if (service == "fetch")
        return m_fetch->configure(server, login.value("token").toString());
    if (login.contains("password")) {
        m_used = login;
        return m_abs->login(server, username, login.value("password").toString());
    }
    m_abs->useLogin(server, username, login.value("token").toString());
    emit signedIn();
}

void LoginVault::fill()
{
    if (m_music->signedIn() && read("music").isEmpty())
        keep("music", m_music->login());
    if (m_fetch->configured() && read("fetch").isEmpty())
        keep("fetch", {{"server", m_fetch->serverUrl()}, {"token", m_fetch->token()}});
    // Signed in before there was a vault, so the password isn't known. Administrators can get a key instead.
    if (!m_abs->loggedIn() || !m_abs->online() || m_asked || !read("abs").isEmpty())
        return;
    m_asked = true;
    m_abs->newDeviceLogin(AbsClient::kAllDevices, [this](const QJsonObject &login) {
        if (!login.value("token").toString().isEmpty()) {
            keep("abs", login);
        } else if (!login.isEmpty()) {
            m_note = tr("Your Audiobookshelf login isn't saved yet. Sign out of it under Settings > Connections and in again once, then new devices get it too.");
            emit changed();
        }
    });
}
