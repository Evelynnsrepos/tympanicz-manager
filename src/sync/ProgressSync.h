// ProgressSync: offline-safe listening progress. Every progress report is written to a
// local store first, then pushed to Audiobookshelf; anything that fails stays pending and
// is retried when the server is reachable again. Also picks the newest of local vs server
// progress when an item is resumed. Listening time the server missed goes there too (ListenLog).
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantMap>

#include "ListenLog.h"

class AbsClient;

class ProgressSync : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY pendingChanged)

public:
    explicit ProgressSync(AbsClient *abs, QObject *parent = nullptr);

    int pendingCount() const { return int(m_pending.size()); }

    // Called with PlayerEngine::progress. info carries itemId/episodeId/sessionId/duration.
    void record(const QVariantMap &info, double currentTime, double timeListened, bool finished);
    // The item is known under another id from now on (a book made here, once it is on the server).
    void rename(const QString &from, const QString &to);
    // The newest of the local record and the server's progress: {currentTime, duration, progress, isFinished}, or empty.
    Q_INVOKABLE QVariantMap place(const QString &itemId, const QString &episodeId) const;
    Q_INVOKABLE double resumeTime(const QString &itemId, const QString &episodeId) const;
    Q_INVOKABLE void flush();

signals:
    void pendingChanged();

private:
    static QString key(const QString &itemId, const QString &episodeId);
    void useAccount();
    void sendAfter(const QString &last);   // the first pending record after this key, then the next ones
    void sendListening();
    void load();
    void save() const;

    AbsClient *m_abs;
    QVariantMap m_local;     // key -> {itemId, episodeId, currentTime, duration, progress, isFinished, lastUpdate}
    QVariantMap m_pending;   // same shape, not yet confirmed by the server
    ListenLog m_listens;     // for the statistics
    bool m_sendingListens = false;
    QVariantMap m_others;    // account -> {local, pending, listens} of the logins that are not in use now
    QString m_account;       // AbsClient::accountId these records belong to
    QTimer m_retry;
    bool m_flushing = false;
};
