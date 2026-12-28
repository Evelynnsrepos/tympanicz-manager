// SyncClient: connects the local profile to the user's self-hosted tympanicz-sync server.
// Link (upload this profile, keep its id), sign in from another device, two-way sync of
// LocalDocs every minute, server-side export and account deletion.
#pragma once

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <functional>

class Profile;
class QNetworkReply;
class QThread;

class SyncClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool linked READ linked NOTIFY linkedChanged)
    Q_PROPERTY(QString server READ server NOTIFY linkedChanged)
    Q_PROPERTY(QString username READ username NOTIFY linkedChanged)
    Q_PROPERTY(bool vaultOpen READ vaultOpen NOTIFY vaultChanged)   // this device can read the saved logins (LoginVault)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString lastSync READ lastSync NOTIFY statusChanged)

public:
    explicit SyncClient(Profile *profile, QObject *parent = nullptr);
    ~SyncClient() override;

    bool linked() const { return !m_token.isEmpty(); }
    QString server() const { return m_server; }
    QString username() const { return m_username; }
    // The key of the saved logins, made from the sync password on the device. The server never stores it.
    QByteArray vaultKey() const { return m_vaultKey; }
    bool vaultOpen() const { return linked() && !m_vaultKey.isEmpty(); }
    Q_INVOKABLE void openVault(const QString &password);        // on a device that was linked before there was a vault
    bool busy() const { return m_busy; }
    QString status() const { return m_status; }
    QString lastSync() const { return m_lastSync; }

    // First device: create the account on the server from this profile (needs an invite).
    Q_INVOKABLE void linkProfile(const QString &server, const QString &invite, const QString &username,
                                 const QString &password);
    // Other devices: sign in; server data wins on the first sync.
    Q_INVOKABLE void signIn(const QString &server, const QString &username, const QString &password);
    // A sign-in of its own for another device: {server, username, token, accountId, vault}. Without a token from a server that is
    // too old or away, empty when not linked. The other device takes it with useLogin.
    void newDeviceLogin(std::function<void(const QJsonObject &)> done);
    void useLogin(const QJsonObject &login);
    Q_INVOKABLE void syncNow();
    // Every 15 seconds instead of every minute, for as long as someone needs it.
    void setFast(const QString &who, bool on);
    qint64 lastSyncAt() const { return m_lastSyncAt; }          // the last round that worked, ms; 0 = none since the start
    void syncSoon();                                            // a moment from now, for something others wait for
    Q_INVOKABLE void unlink();                                  // sign out; local data stays
    Q_INVOKABLE void exportServerData(const QUrl &file);
    Q_INVOKABLE void deleteServerAccount(const QString &password);
    void forgetSecrets();                                       // for "delete all my data"

    // https always; plain http only for localhost and LAN addresses.
    static bool acceptableUrl(const QString &url);

    // One call to the server with this device's login, outside the sync rounds. status 0: not reached, with body "error".
    using Done = std::function<void(int status, const QJsonObject &body)>;
    QNetworkReply *request(const QByteArray &verb, const QString &path, const QJsonObject &body, int timeoutMs, Done done);

signals:
    void synced();                           // a round has worked
    void linkedChanged();
    void vaultChanged();
    void passwordGiven();                    // the user signed in here by hand
    // The server made or found accounts for a new user: {abs, music, fetch}, and the services where the name is taken.
    void loginsGiven(const QJsonObject &logins, const QStringList &taken);
    void busyChanged();
    void statusChanged();
    void applied(const QStringList &keys);   // documents written from the server

private:
    void call(const QByteArray &verb, const QString &path, const QJsonObject &body, Done done);
    void makeVaultKey(const QString &password);
    void setVaultKey(const QByteArray &key);
    void adopt(const QString &server, const QJsonObject &reply, bool firstSyncFromServer);
    void pullThenPush();
    void push(QSet<QString> changed);
    void loadState();
    void saveState() const;
    void setStatus(const QString &s);
    void setBusy(bool b);

    Profile *m_profile;
    QNetworkAccessManager m_net;
    QTimer m_timer, m_soon;
    QString m_server, m_username, m_token, m_status, m_lastSync;
    QByteArray m_vaultKey;
    QThread *m_deriving = nullptr;
    QStringList m_hurried;                 // who asked for setFast
    qint64 m_lastSyncAt = 0;
    bool m_busy = false;
    bool m_serverWins = false;             // first sync after signIn
    qint64 m_since = 0;                    // server "changed" stamp of the last pull
    QJsonObject m_known;                   // key -> {fp, at}: what we last synced
};
