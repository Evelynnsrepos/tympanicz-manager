// SpotifyAuth: signs in to Spotify with the official PKCE flow (the user's own Client ID, no secret),
// catches the browser redirect on http://127.0.0.1:8888/callback, keeps the refresh token in the
// keychain so the login survives restarts, and hands out fresh access tokens.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <functional>

class QTcpServer;

class SpotifyAuth : public QObject
{
    Q_OBJECT
public:
    static constexpr quint16 kPort = 8888;   // same redirect as tools/spotify-export, so one app setup covers both
    static QString redirectUri() { return QStringLiteral("http://127.0.0.1:8888/callback"); }
    static QString challengeFor(const QString &verifier);   // base64url(sha256(verifier)), public for tests

    explicit SpotifyAuth(QObject *parent = nullptr);

    QString clientId() const { return m_clientId; }
    bool signedIn() const { return !m_refresh.isEmpty(); }

    // Opens Spotify's login page in the browser; emits signedInChanged or failed.
    void signIn(const QString &clientId);
    void signOut();
    // Calls done with a valid access token (refreshing when needed), or an empty string on failure.
    void withToken(std::function<void(const QString &)> done, bool forceRefresh = false);

signals:
    void signedInChanged();
    void failed(const QString &message);

private:
    void exchange(const QList<QPair<QString, QString>> &form, std::function<void(bool)> done);
    void stopListening();

    QNetworkAccessManager m_net;
    QTcpServer *m_server = nullptr;
    QString m_clientId, m_refresh, m_access, m_verifier, m_state;
    qint64 m_expires = 0;   // ms since epoch
    QList<std::function<void(const QString &)>> m_waiting;   // callers queued behind one refresh
};
