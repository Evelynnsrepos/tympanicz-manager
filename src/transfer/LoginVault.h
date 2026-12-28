// LoginVault (`Logins` in QML): the logins for Audiobookshelf, the music server and Get music, kept on the user's sync
// server so that a new device only signs in there. They are encrypted with a key made from the sync password
// (SyncClient::vaultKey), and travel as LocalDocs "login/abs.json", "login/music.json" and "login/fetch.json".
#pragma once

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QStringList>

class AbsClient;
class FetchClient;
class NavidromeSource;
class SyncClient;

class LoginVault : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList saved READ saved NOTIFY changed)   // names of the services that new devices get
    Q_PROPERTY(QString note READ note NOTIFY changed)         // something the user still has to do, or empty

public:
    LoginVault(AbsClient *abs, NavidromeSource *music, FetchClient *fetch, SyncClient *sync, QObject *parent = nullptr);

    QStringList saved() const;
    QString note() const { return m_note; }

    // {} when it was changed, is for another service or has another key.
    static QByteArray seal(const QByteArray &key, const QString &service, const QJsonObject &login);
    static QJsonObject open(const QByteArray &key, const QString &service, const QByteArray &box);
    // The address of a service as seen from here. Next to the sync server it moves along with that one's address:
    // from "localhost" to the home network, and to Tailscale, where every port is 10000 higher.
    static QString addressHere(const QString &server, const QString &syncThen, const QString &syncNow);

signals:
    void changed();
    void signedIn();   // Audiobookshelf, with a login from here

private:
    QJsonObject read(const QString &service) const;
    void keep(const QString &service, QJsonObject login);   // now, or once there is a key
    void round();                                            // after each sync
    void use(const QString &service);
    void fill();                                             // what this device is signed in to and the vault lacks
    bool has(const QString &service) const;
    void signedOutHere(const QString &service, bool out);

    AbsClient *m_abs;
    NavidromeSource *m_music;
    FetchClient *m_fetch;
    SyncClient *m_sync;
    QHash<QString, QJsonObject> m_waiting;   // logins from before there was a key
    QSet<QByteArray> m_tried;                // boxes used since the start: a wrong password isn't sent every minute
    QJsonObject m_used;                      // the Audiobookshelf login on its way
    QString m_note;
    bool m_hadMusic, m_hadFetch, m_asked = false;
};
