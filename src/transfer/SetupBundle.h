// SetupBundle: what goes from one device to another when a new one is set up: a login of its own for every server,
// and the settings, themes and playlists that also sync. Downloads, window state and file paths stay behind.
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <functional>

class AbsClient;
class FetchClient;
class NavidromeSource;
class SyncClient;

class SetupBundle : public QObject
{
    Q_OBJECT
public:
    SetupBundle(AbsClient *abs, NavidromeSource *music, FetchClient *fetch, SyncClient *sync, QObject *parent = nullptr);

    // Logins this device has already and keeps, so that the other one doesn't make new ones.
    QJsonArray have() const;
    // Everything for the device with this name. Asks the servers for its logins, so the answer takes a moment.
    void collect(const QString &device, const QJsonArray &has, std::function<void(const QJsonObject &)> done);
    // Puts it in place here. `from` is the other device's address, for servers that run on it as "localhost".
    // Returns {got: [names of what works now], todo: [sentences about what the user still has to do]}.
    QJsonObject apply(const QJsonObject &bundle, const QString &from);

signals:
    void applied(const QStringList &keys);   // LocalDocs keys that were written

private:
    AbsClient *m_abs;
    NavidromeSource *m_music;
    FetchClient *m_fetch;
    SyncClient *m_sync;
};
