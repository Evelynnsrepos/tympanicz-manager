// Api implementation: request validation, auth checks and Store calls for each route.
#include "Api.h"
#include "Store.h"

#include <QDateTime>
#include <QHttpServer>
#include <QHttpServerRequest>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QUrlQuery>
#include <QUuid>

using Status = QHttpServerResponse::StatusCode;

namespace {
constexpr qsizetype kMaxBody = 16 * 1024 * 1024;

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
QJsonObject json(const QHttpServerRequest &req)
{
    if (req.body().size() > kMaxBody)
        return {};
    return QJsonDocument::fromJson(req.body()).object();
}

bool validUsername(const QString &u)
{
    static const QRegularExpression re("^[A-Za-z0-9._-]{2,64}$");
    return re.match(u).hasMatch();
}
}

void Api::install(QHttpServer &server)
{
    using M = QHttpServerRequest::Method;
    server.route("/api/v1/info", M::Get, [this] { return info(); });
    server.route("/api/v1/link", M::Post, [this](const QHttpServerRequest &r) { return link(json(r)); });
    server.route("/api/v1/login", M::Post, [this](const QHttpServerRequest &r) { return login(json(r)); });
    server.route("/api/v1/logout", M::Post, [this](const QHttpServerRequest &r) { return logout(bearer(r)); });
    server.route("/api/v1/sync", M::Get, [this](const QHttpServerRequest &r) {
        return pull(bearer(r), QUrlQuery(r.url()).queryItemValue("since").toLongLong());
    });
    server.route("/api/v1/sync", M::Put, [this](const QHttpServerRequest &r) { return push(bearer(r), json(r)); });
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
