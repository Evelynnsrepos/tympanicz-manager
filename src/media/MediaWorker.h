// MediaWorker: the media thread's side of MediaStore. Owns the RemoteFiles and the StreamServer, starts the
// next file when one has been read to its end, and keeps the stream cache under its size limit.
#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QUrl>

class RemoteFile;
class StreamServer;

class MediaWorker : public QObject
{
    Q_OBJECT
public:
    explicit MediaWorker(const QString &secret) : m_secret(secret) {}
    quint16 begin();   // in the thread; returns the port
    void finish();     // in the thread, before it ends

    struct Source { QString path; QUrl url; double duration = 0; QString next; };
    void setSource(const QString &id, const Source &source);
    void prepare(const QString &id);
    void fetch(const QString &id, const Source &source, double from, double to);
    void setUrl(const QString &id, const QUrl &url);
    void stopFetching(const QString &id);
    void forget(const QString &id);
    void networkIsBack();
    void setAhead(double seconds);

    static QString cacheDir();

signals:
    void fetchProgress(const QString &id, double fraction);
    void fetched(const QString &id, bool wholeFile);
    void fetchTrouble(const QString &id, int tries, const QString &message);
    void fetchFailed(const QString &id, int status, const QString &message);
    void urlNeeded(const QString &id);
    void stalled(const QString &id, bool on);

private:
    RemoteFile *open(const QString &id);
    void checkStalled(const QString &id);
    void setStalled(const QString &id, bool on);
    void tidy();   // lets go of files nobody uses, and keeps the cache small

    QString m_secret;
    QNetworkAccessManager *m_net = nullptr;
    StreamServer *m_server = nullptr;
    QHash<QString, Source> m_sources;
    QHash<QString, RemoteFile *> m_files;
    QSet<QString> m_fetching, m_stalled, m_prepared;
    double m_ahead = 600;
};
