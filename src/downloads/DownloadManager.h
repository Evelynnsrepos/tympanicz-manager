// DownloadManager: downloads items (all audio files + cover + metadata) from Audiobookshelf
// for offline playback, one file at a time with resume-safe .part files. Tracks storage use,
// enforces a storage limit, and builds player info that points at the local files.
#pragma once

#include <QDir>
#include <QFile>
#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QVariantList>

class AbsClient;

class DownloadManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList downloads READ downloads NOTIFY downloadsChanged)   // finished, newest first
    Q_PROPERTY(QVariantList queue READ queue NOTIFY queueChanged)               // waiting + active
    Q_PROPERTY(double activeProgress READ activeProgress NOTIFY activeProgressChanged)
    Q_PROPERTY(qint64 bytesUsed READ bytesUsed NOTIFY downloadsChanged)
    Q_PROPERTY(int storageLimitMb READ storageLimitMb WRITE setStorageLimitMb NOTIFY settingsChanged)  // 0 = none
    Q_PROPERTY(bool autoDeleteFinished READ autoDeleteFinished WRITE setAutoDeleteFinished NOTIFY settingsChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit DownloadManager(AbsClient *abs, QObject *parent = nullptr);

    Q_INVOKABLE void download(const QString &itemId, const QString &episodeId = {});
    // Queues a download whose files are already known (non-Audiobookshelf sources such as Navidrome).
    // spec: {itemId, title, author, duration, mediaType, url, ext, cover}
    void downloadDirect(const QVariantMap &spec);
    Q_INVOKABLE void cancel(const QString &itemId, const QString &episodeId = {});
    Q_INVOKABLE void remove(const QString &itemId, const QString &episodeId = {});
    Q_INVOKABLE bool isDownloaded(const QString &itemId, const QString &episodeId = {}) const;
    Q_INVOKABLE bool isQueued(const QString &itemId, const QString &episodeId = {}) const;
    // Player info (see PlayerEngine::load) for a downloaded item, or an empty map.
    QVariantMap localInfo(const QString &itemId, const QString &episodeId = {}) const;
    // Books made on this device (AudiobookMaker, ids "tts_…") are also on the server once uploaded. Its item id
    // for such a book (empty: not there, or on another server), and the way back (any other id stays as it is).
    Q_INVOKABLE QString serverId(const QString &itemId) const;
    QString localId(const QString &itemId) const;
    // Downloaded items as library entries, for browsing while offline.
    QVariantList offlineItems() const;

    QVariantList downloads() const { return m_done; }
    QVariantList queue() const;
    double activeProgress() const { return m_activeProgress; }
    qint64 bytesUsed() const { return m_bytesUsed; }
    int storageLimitMb() const { return m_limitMb; }
    void setStorageLimitMb(int mb);
    bool autoDeleteFinished() const { return m_autoDelete; }
    void setAutoDeleteFinished(bool on);
    QString error() const { return m_error; }
    // Root of the offline media folders (other modules may add items there, then call scan()).
    QString rootPath() const { return m_root.path(); }
    void scan();

signals:
    void downloadsChanged();
    void queueChanged();
    void activeProgressChanged();
    void settingsChanged();
    void errorChanged();

private:
    struct Job {
        QString itemId, episodeId;
        QVariantMap meta;            // written to meta.json when complete
        QStringList urls, files;     // remaining files to fetch; a url starting with / is on Audiobookshelf
        int id = 0;
    };

    static QString key(const QString &itemId, const QString &episodeId);
    QDir itemDir(const QString &k) const;
    void prepare(const QVariantMap &item, const QString &episodeId);
    void startNext();
    void beginFiles();
    bool stillCurrent(int id) const;
    void fetchNextFile();
    void fetch(const QUrl &url);
    void finishJob();
    void failJob(const QString &message);
    void setError(const QString &e);

    AbsClient *m_abs;
    QNetworkAccessManager m_net;
    QDir m_root;
    QList<Job> m_jobs;               // m_jobs.first() is active when m_active
    int m_lastJob = 0;
    bool m_active = false;
    QPointer<QNetworkReply> m_reply;
    QFile m_file;
    double m_activeProgress = 0;
    int m_activeFileIndex = 0, m_activeFileCount = 0;
    QVariantList m_done;
    QHash<QString, QPair<QString, QString>> m_onServer;   // server item id -> {local id, server}, for made books
    qint64 m_bytesUsed = 0;
    int m_limitMb = 0;
    bool m_autoDelete = false;
    QString m_error;
};
