// Api: the sync server's HTTP routes (/api/v1/...): link a device profile, log in/out,
// sync documents, control the account's other devices, export everything, delete the account. JSON in, JSON out.
#pragma once

#include "Auth.h"
#include "Relay.h"

#include <QHttpServerResponse>
#include <QNetworkAccessManager>
#include <QUrl>
#include <functional>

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
    // Also makes the new user's Audiobookshelf and Navidrome accounts, where tympanicz-fetch does that (setAccountsService).
    void linkWithAccounts(const QJsonObject &body, std::function<void(QHttpServerResponse)> reply);
    void setAccountsService(const QUrl &url, const QString &token) { m_accountsUrl = url; m_accountsToken = token; }
    QHttpServerResponse login(const QJsonObject &body);
    QHttpServerResponse newSession(const QString &token);   // for another device of the same account
    QHttpServerResponse logout(const QString &token);
    QHttpServerResponse pull(const QString &token, qint64 since);
    QHttpServerResponse push(const QString &token, const QJsonObject &body);
    // The account's devices among themselves (Relay). `reply` is called at once, or when there is something to tell.
    void devicesWait(const QString &token, const QJsonObject &body, std::function<void(QHttpServerResponse)> reply);
    QHttpServerResponse devicesState(const QString &token, const QJsonObject &body);
    QHttpServerResponse devicesCommand(const QString &token, const QJsonObject &body);
    QHttpServerResponse exportAll(const QString &token);
    QHttpServerResponse deleteAccount(const QString &token, const QJsonObject &body);

private:
    QString accountFor(const QString &token) const;   // empty if the token is unknown
    QHttpServerResponse issueToken(const QString &accountId);

    Store &m_store;
    LoginLimiter m_limiter;
    Relay m_relay;
    QUrl m_accountsUrl;
    QString m_accountsToken;
    QNetworkAccessManager m_net;
};
