// Api: the sync server's HTTP routes (/api/v1/...): link a device profile, log in/out,
// sync documents, export everything, delete the account. JSON in, JSON out.
#pragma once

#include "Auth.h"

#include <QHttpServerResponse>

class QHttpServer;
class QHttpServerRequest;
class Store;

class Api
{
public:
    explicit Api(Store &store) : m_store(store) {}
    void install(QHttpServer &server);

    // Route handlers, public so tests can call them without a socket.
    QHttpServerResponse info() const;
    QHttpServerResponse link(const QJsonObject &body);
    QHttpServerResponse login(const QJsonObject &body);
    QHttpServerResponse logout(const QString &token);
    QHttpServerResponse pull(const QString &token, qint64 since);
    QHttpServerResponse push(const QString &token, const QJsonObject &body);
    QHttpServerResponse exportAll(const QString &token);
    QHttpServerResponse deleteAccount(const QString &token, const QJsonObject &body);

private:
    QString accountFor(const QString &token) const;   // empty if the token is unknown
    QHttpServerResponse issueToken(const QString &accountId);

    Store &m_store;
    LoginLimiter m_limiter;
};
