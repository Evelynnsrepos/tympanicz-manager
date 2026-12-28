// Api implementation: request validation, auth checks and Store calls for each route.
#include "Api.h"
#include "Store.h"

#include <QDateTime>
#include <QHttpServer>
#include <QHttpServerRequest>
#include <QHttpServerResponder>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <QUrlQuery>
#include <QUuid>
#include <memory>

using Status = QHttpServerResponse::StatusCode;

namespace {
constexpr qsizetype kMaxBody = 16 * 1024 * 1024;
constexpr qsizetype kMaxLive = 512 * 1024;   // kept in memory: what a device plays, with 300 queue entries

QHttpServerResponse error(Status status, const QString &message)
{
    return QHttpServerResponse(QJsonObject{{"error", message}}, status);
}

QString bearer(const QHttpServerRequest &req)
{
    const QByteArray h = req.headers().value(QHttpHeaders::WellKnownHeader::Authorization).toByteArray();
    return h.startsWith("Bearer ") ? QString::fromLatin1(h.mid(7)).trimmed() : QString();
}

// Parses the body, or returns an empty object for a missing / oversized / non-object body.
QJsonObject json(const QHttpServerRequest &req, qsizetype most = kMaxBody)
{
    if (req.body().size() > most)
        return {};
    return QJsonDocument::fromJson(req.body()).object();
}

bool validUsername(const QString &u)
{
    static const QRegularExpression re("^[A-Za-z0-9._-]{2,64}$");
    return re.match(u).hasMatch();
}

bool validDevice(const QJsonValue &id) { return !id.toString().isEmpty() && id.toString().size() <= 64; }
}

void Api::install(QHttpServer &server)
{
    using M = QHttpServerRequest::Method;
    server.route("/api/v1/info", M::Get, [this] { return info(); });
    server.route("/api/v1/link", M::Post, [this](const QHttpServerRequest &r, QHttpServerResponder &responder) {
        const auto held = std::make_shared<QHttpServerResponder>(std::move(responder));
        linkWithAccounts(json(r), [held](QHttpServerResponse answer) { held->sendResponse(answer); });
    });
    server.route("/api/v1/login", M::Post, [this](const QHttpServerRequest &r) { return login(json(r)); });
    server.route("/api/v1/session", M::Post, [this](const QHttpServerRequest &r) { return newSession(bearer(r)); });
    server.route("/api/v1/logout", M::Post, [this](const QHttpServerRequest &r) { return logout(bearer(r)); });
    server.route("/api/v1/sync", M::Get, [this](const QHttpServerRequest &r) {
        return pull(bearer(r), QUrlQuery(r.url()).queryItemValue("since").toLongLong());
    });
    server.route("/api/v1/sync", M::Put, [this](const QHttpServerRequest &r) { return push(bearer(r), json(r)); });
    server.route("/api/v1/devices/wait", M::Post, [this](const QHttpServerRequest &r, QHttpServerResponder &responder) {
        const auto held = std::make_shared<QHttpServerResponder>(std::move(responder));
        devicesWait(bearer(r), json(r, kMaxLive), [held](QHttpServerResponse answer) { held->sendResponse(answer); });
    });
    server.route("/api/v1/devices/state", M::Put, [this](const QHttpServerRequest &r) { return devicesState(bearer(r), json(r, kMaxLive)); });
    server.route("/api/v1/devices/command", M::Post, [this](const QHttpServerRequest &r) { return devicesCommand(bearer(r), json(r, kMaxLive)); });
    auto *tick = new QTimer(&server);
    QObject::connect(tick, &QTimer::timeout, &server, [this] { m_relay.tick(); });
    tick->start(1000);
    server.route("/api/v1/export", M::Get, [this](const QHttpServerRequest &r) { return exportAll(bearer(r)); });
    server.route("/api/v1/account", M::Delete, [this](const QHttpServerRequest &r) {
        return deleteAccount(bearer(r), json(r));
    });
}

QHttpServerResponse Api::info() const
{
    return QHttpServerResponse(QJsonObject{{"name", "tympanicz-sync"}, {"api", 1}});
}

QHttpServerResponse Api::link(const QJsonObject &body)
{
    const QString id = body.value("profileId").toString();
    const QString username = body.value("username").toString().trimmed();
    const QString password = body.value("password").toString();
    if (QUuid::fromString(id).isNull() || !validUsername(username))
        return error(Status::BadRequest, "profileId must be a UUID; username 2-64 of A-Z a-z 0-9 . _ -");
    if (!Auth::passwordAcceptable(password))
        return error(Status::BadRequest, "password must be at least 10 characters");
    // Reject a bad invite before the conflict check, so an unauthenticated caller can't tell an
    // existing username/profile (409) apart from a wrong invite (403) and enumerate accounts.
    if (!m_store.inviteExists(body.value("invite").toString()))
        return error(Status::Forbidden, "invite code is wrong or already used");
    if (!m_store.accountByName(username).id.isEmpty() || !m_store.accountById(id).id.isEmpty())
        return error(Status::Conflict, "username or profile already exists on this server");
    if (!m_store.useInvite(body.value("invite").toString()))
        return error(Status::Forbidden, "invite code is wrong or already used");
    if (!m_store.createAccount({id, username, Auth::hashPassword(password)}))
        return error(Status::Conflict, "username or profile already exists on this server");
    m_store.putDocs(id, body.value("docs").toArray());
    return issueToken(id);
}

void Api::linkWithAccounts(const QJsonObject &body, std::function<void(QHttpServerResponse)> reply)
{
    QHttpServerResponse linked = link(body);
    if (linked.statusCode() != Status::Ok || m_accountsToken.isEmpty())
        return reply(std::move(linked));
    QNetworkRequest req(m_accountsUrl);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("Authorization", "Bearer " + m_accountsToken.toUtf8());
    req.setTransferTimeout(20000);   // the app waits 30 seconds
    const QJsonObject user{{"username", body.value("username").toString().trimmed()}, {"password", body.value("password")}};
    QNetworkReply *made = m_net.post(req, QJsonDocument(user).toJson());
    QObject::connect(made, &QNetworkReply::finished, made, [made, reply, answer = QJsonDocument::fromJson(linked.data()).object()]() mutable {
        made->deleteLater();
        // The sync account is there either way; what is missing can be signed in to by hand.
        if (made->error() != QNetworkReply::NoError)
            qWarning("Accounts for a new user: %s", qPrintable(made->errorString()));
        const QJsonObject got = QJsonDocument::fromJson(made->readAll()).object();
        for (const QString key : {"logins", "taken"})
            if (got.contains(key))
                answer.insert(key, got.value(key));
        reply(QHttpServerResponse(answer));
    });
}

QHttpServerResponse Api::login(const QJsonObject &body)
{
    const QString username = body.value("username").toString().trimmed();
    if (m_limiter.blocked(username))
        return error(Status::TooManyRequests, "too many wrong passwords, try again later");
    const Store::Account a = m_store.accountByName(username);
    // Hash even for unknown users so response time doesn't reveal which names exist.
    const bool ok = Auth::verifyPassword(body.value("password").toString(),
                                         a.id.isEmpty() ? Auth::hashPassword("x") : a.hash) && !a.id.isEmpty();
    if (!ok) {
        m_limiter.failed(username);
        return error(Status::Unauthorized, "wrong username or password");
    }
    m_limiter.succeeded(username);
    return issueToken(a.id);
}

QHttpServerResponse Api::newSession(const QString &token)
{
    const QString account = accountFor(token);
    return account.isEmpty() ? error(Status::Unauthorized, "sign in again") : issueToken(account);
}

QHttpServerResponse Api::logout(const QString &token)
{
    m_store.removeSession(Auth::tokenHash(token));
    return QHttpServerResponse(Status::NoContent);
}

QHttpServerResponse Api::pull(const QString &token, qint64 since)
{
    const QString account = accountFor(token);
    if (account.isEmpty())
        return error(Status::Unauthorized, "sign in again");
    return QHttpServerResponse(QJsonObject{{"docs", m_store.docsSince(account, since)}});
}

QHttpServerResponse Api::push(const QString &token, const QJsonObject &body)
{
    const QString account = accountFor(token);
    if (account.isEmpty())
        return error(Status::Unauthorized, "sign in again");
    return QHttpServerResponse(QJsonObject{{"changed", m_store.putDocs(account, body.value("docs").toArray())}});
}

void Api::devicesWait(const QString &token, const QJsonObject &body, std::function<void(QHttpServerResponse)> reply)
{
    const QString account = accountFor(token);
    if (account.isEmpty())
        return reply(error(Status::Unauthorized, "sign in again"));
    if (!validDevice(body.value("device")))
        return reply(error(Status::BadRequest, "device id missing"));
    if (!m_relay.wait(account, body, [reply](const QJsonObject &answer) { reply(QHttpServerResponse(answer)); }))
        reply(error(Status::TooManyRequests, "too many devices"));
}

QHttpServerResponse Api::devicesState(const QString &token, const QJsonObject &body)
{
    const QString account = accountFor(token);
    if (account.isEmpty())
        return error(Status::Unauthorized, "sign in again");
    const bool known = m_relay.publish(account, body.value("device").toString(), body.value("state").toObject());
    return known ? QHttpServerResponse(Status::NoContent) : error(Status::Conflict, "this device isn't waiting for commands");
}

QHttpServerResponse Api::devicesCommand(const QString &token, const QJsonObject &body)
{
    const QString account = accountFor(token);
    if (account.isEmpty())
        return error(Status::Unauthorized, "sign in again");
    const bool there = m_relay.command(account, body.value("to").toString(), body.value("command").toObject());
    return there ? QHttpServerResponse(Status::NoContent) : error(Status::Gone, "that device is not there");
}

QHttpServerResponse Api::exportAll(const QString &token)
{
    const QString account = accountFor(token);
    if (account.isEmpty())
        return error(Status::Unauthorized, "sign in again");
    const Store::Account a = m_store.accountById(account);
    return QHttpServerResponse(QJsonObject{
        {"format", "tympanicz-sync-export-1"},
        {"exportedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"account", QJsonObject{{"id", a.id}, {"username", a.username}}},
        {"docs", m_store.docsSince(account, 0)},
    });
}

QHttpServerResponse Api::deleteAccount(const QString &token, const QJsonObject &body)
{
    const QString account = accountFor(token);
    if (account.isEmpty())
        return error(Status::Unauthorized, "sign in again");
    if (!Auth::verifyPassword(body.value("password").toString(), m_store.accountById(account).hash))
        return error(Status::Forbidden, "password needed to delete the account");
    m_store.deleteAccount(account);
    m_relay.forget(account);
    return QHttpServerResponse(Status::NoContent);
}

QString Api::accountFor(const QString &token) const
{
    return token.isEmpty() ? QString() : m_store.sessionAccount(Auth::tokenHash(token));
}

QHttpServerResponse Api::issueToken(const QString &accountId)
{
    const QString token = Auth::newToken();
    m_store.addSession(Auth::tokenHash(token), accountId);
    return QHttpServerResponse(QJsonObject{{"token", token}, {"accountId", accountId},
                                           {"username", m_store.accountById(accountId).username}});
}
