// Profile: the local Tympanicz account. A permanent random id (kept when the account is later
// linked to a self-hosted sync server), a display name, and GDPR export / wipe of local data.
#pragma once

#include <QObject>
#include <QUrl>

class Profile : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString id READ id NOTIFY idChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
    explicit Profile(QObject *parent = nullptr);

    QString id() const { return m_id; }
    QString name() const { return m_name; }
    void setName(const QString &name);
    void adoptId(const QString &id);   // take the server account's id when signing in elsewhere
    QString status() const { return m_status; }

    // Everything the app stores about the user, without secrets or media files, as one JSON
    // file (Art. 15 / 20 GDPR).
    Q_INVOKABLE bool exportData(const QUrl &file);
    QByteArray exportJson() const;

    // Deletes settings and the whole app data and cache folders. Keychain entries are removed
    // by their owners first (see AppContext::deleteAllData).
    void wipe();

signals:
    void idChanged();
    void nameChanged();
    void statusChanged();

private:
    void setStatus(const QString &s);

    QString m_id, m_name, m_status;
};
