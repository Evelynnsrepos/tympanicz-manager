// SpotifyAuth implementation: PKCE login through the system browser, a one-shot loopback HTTP
// listener for the redirect, and token refresh (Spotify rotates refresh tokens, so each new one is saved).
#include "SpotifyAuth.h"

#include "core/SecretStore.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>
#include <utility>

namespace {
const QString kRefreshKey = QStringLiteral("spotify/refresh");
const char *kScopes = "playlist-read-private playlist-read-collaborative user-library-read "
                      "user-read-playback-state user-modify-playback-state user-read-currently-playing";

QString randomUrlSafe(int bytes)
{
    QByteArray raw(bytes, Qt::Uninitialized);
    for (char &c : raw)
        c = char(QRandomGenerator::system()->bounded(256));
    return QString::fromLatin1(raw.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}
}

QString SpotifyAuth::challengeFor(const QString &verifier)
{
    return QString::fromLatin1(QCryptographicHash::hash(verifier.toLatin1(), QCryptographicHash::Sha256)
                                   .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

SpotifyAuth::SpotifyAuth(QObject *parent) : QObject(parent)
{
    m_clientId = QSettings().value("spotify/clientId").toString();
    if (!m_clientId.isEmpty())
        m_refresh = SecretStore::read(kRefreshKey);
}

void SpotifyAuth::signIn(const QString &clientId)
{
    m_clientId = clientId.trimmed();
    if (m_clientId.isEmpty()) {
        emit failed(tr("Paste your Spotify Client ID first"));
        return;
    }
    QSettings().setValue("spotify/clientId", m_clientId);
    stopListening();
    // shortcut: loopback redirect; iOS can suspend the app meanwhile. Use a custom URL scheme if iOS logins fail.
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::LocalHost, kPort)) {
        emit failed(tr("Port %1 is busy, so the Spotify login can't come back to Tympanicz").arg(kPort));
        stopListening();
        return;
    }
    m_verifier = randomUrlSafe(64);
    m_state = randomUrlSafe(16);
    connect(m_server, &QTcpServer::newConnection, this, [this] {
        QTcpSocket *sock = m_server->nextPendingConnection();
        connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        connect(sock, &QTcpSocket::readyRead, this, [this, sock] {
            const QByteArray line = sock->readLine();   // "GET /callback?code=..&state=.. HTTP/1.1"
            const QUrlQuery q(QUrl(QString::fromLatin1(line.split(' ').value(1))).query());
            const bool ours = q.queryItemValue("state") == m_state && !m_state.isEmpty();
            const QString code = q.queryItemValue("code");
            const QByteArray page = ours && !code.isEmpty()
                ? "Signed in to Spotify. You can close this tab and go back to Tympanicz."
                : "Spotify login did not finish. Go back to Tympanicz and try again.";
            sock->write("HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nConnection: close\r\n\r\n" + page);
            sock->disconnectFromHost();
            if (!ours)
                return;   // a stray request (favicon, another tab): keep waiting
            stopListening();
            m_state.clear();
            if (code.isEmpty()) {
                emit failed(tr("Spotify login was cancelled (%1)").arg(q.queryItemValue("error")));
                return;
            }
            exchange({{"grant_type", "authorization_code"}, {"code", code}, {"redirect_uri", redirectUri()},
                      {"client_id", m_clientId}, {"code_verifier", m_verifier}},
                     [this](bool ok) { if (ok) emit signedInChanged(); });
        });
    });
    QUrl url("https://accounts.spotify.com/authorize");
    QUrlQuery q;
    for (const auto &[k, v] : QList<QPair<QString, QString>>{
             {"client_id", m_clientId}, {"response_type", "code"}, {"redirect_uri", redirectUri()},
             {"scope", kScopes}, {"code_challenge_method", "S256"}, {"code_challenge", challengeFor(m_verifier)},
             {"state", m_state}})
        q.addQueryItem(k, QString::fromUtf8(QUrl::toPercentEncoding(v)));
    url.setQuery(q);
    QDesktopServices::openUrl(url);
}

void SpotifyAuth::signOut()
{
    stopListening();
    m_refresh.clear();
    m_access.clear();
    m_expires = 0;
    SecretStore::remove(kRefreshKey);
    emit signedInChanged();
}

void SpotifyAuth::withToken(std::function<void(const QString &)> done, bool forceRefresh)
{
    if (!forceRefresh && !m_access.isEmpty() && QDateTime::currentMSecsSinceEpoch() < m_expires - 60000) {
        done(m_access);
        return;
    }
    if (m_refresh.isEmpty()) {
        done({});
        return;
    }
    m_waiting << done;
    if (m_waiting.size() > 1)
        return;   // a refresh is already on its way
    exchange({{"grant_type", "refresh_token"}, {"refresh_token", m_refresh}, {"client_id", m_clientId}}, [this](bool) {
        const auto waiting = std::exchange(m_waiting, {});
        for (const auto &cb : waiting)
            cb(m_access);
    });
}

void SpotifyAuth::exchange(const QList<QPair<QString, QString>> &form, std::function<void(bool)> done)
{
    QNetworkRequest req(QUrl("https://accounts.spotify.com/api/token"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    req.setTransferTimeout(20000);
    QUrlQuery body;
    for (const auto &[k, v] : form)
        body.addQueryItem(k, QString::fromUtf8(QUrl::toPercentEncoding(v)));
    QNetworkReply *reply = m_net.post(req, body.query(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply, done] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QVariantMap v = QJsonDocument::fromJson(reply->readAll()).toVariant().toMap();
        const QString access = v.value("access_token").toString();
        if (access.isEmpty()) {
            m_access.clear();
            if (status == 400 && v.value("error") == "invalid_grant" && !m_refresh.isEmpty()) {
                signOut();   // the login was revoked: only now ask the user again
                emit failed(tr("Spotify signed you out. Sign in again."));
            } else {
                emit failed(tr("Spotify login: %1").arg(v.value("error_description", reply->errorString()).toString()));
            }
            done(false);
            return;
        }
        m_access = access;
        m_expires = QDateTime::currentMSecsSinceEpoch() + v.value("expires_in", 3600).toLongLong() * 1000;
        const QString refresh = v.value("refresh_token").toString();
        if (!refresh.isEmpty() && refresh != m_refresh) {
            m_refresh = refresh;
            SecretStore::write(kRefreshKey, refresh);
        }
        done(true);
    });
}

void SpotifyAuth::stopListening()
{
    if (!m_server)
        return;
    m_server->close();
    m_server->deleteLater();
    m_server = nullptr;
}
