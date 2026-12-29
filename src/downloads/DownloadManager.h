// DownloadManager: what is kept on this device: books, single parts of books, episodes, ebooks and music
// server songs, one folder each (media/<key>/: meta.json, the audio files, cover). Jobs run one at a time
// through MediaStore, go on after lost connections and restarts, and respect a storage limit. Builds player
// info where the parts that aren't here come from the server.
#pragma once

#include <QDir>
#include <QHash>
#include <QSet>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <functional>

class AbsClient;
class MediaStore;

class DownloadManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList downloads READ downloads NOTIFY downloadsChanged)   // newest first; "parts" when not all of it is here
    Q_PROPERTY(int count READ count NOTIFY downloadsChanged)                    // use it in bindings that call isDownloaded()
    Q_PROPERTY(QVariantList queue READ queue NOTIFY queueChanged)               // waiting + active
    Q_PROPERTY(double activeProgress READ activeProgress NOTIFY activeProgressChanged)
    Q_PROPERTY(bool waiting READ waiting NOTIFY queueChanged)                   // for the connection; goes on by itself
    Q_PROPERTY(qint64 bytesUsed READ bytesUsed NOTIFY downloadsChanged)
    Q_PROPERTY(int storageLimitMb READ storageLimitMb WRITE setStorageLimitMb NOTIFY settingsChanged)  // 0 = none
    Q_PROPERTY(bool autoDeleteFinished READ autoDeleteFinished WRITE setAutoDeleteFinished NOTIFY settingsChanged)
    // While listening to a book or podcast, keep this many minutes ahead on the device (0 = off).
    Q_PROPERTY(int keepAheadMinutes READ keepAheadMinutes WRITE setKeepAheadMinutes NOTIFY settingsChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    // What a music server song is made of: {title, author, album, duration, mediaType, url, ext, cover}, empty: not now.
    using SongLookup = std::function<void(const QString &itemId, std::function<void(const QVariantMap &spec)> done)>;

    DownloadManager(AbsClient *abs, MediaStore *store, QObject *parent = nullptr);
    void setSongLookup(SongLookup f) { m_song = std::move(f); }
    void resume();   // goes on with what was queued when the app was closed; call once everything is wired

    // Everything of a book, episode, ebook or song ("nd:"). `title` is for the queue until the server has answered.
    Q_INVOKABLE void download(const QString &itemId, const QString &episodeId = {}, const QString &title = {});
    // A stretch of a book or episode, in seconds.
    Q_INVOKABLE void downloadPart(const QString &itemId, const QString &episodeId, double from, double to, const QString &title = {});
    // Every episode of a podcast that isn't here yet; with unfinishedOnly without those already heard.
    Q_INVOKABLE void downloadEpisodes(const QString &itemId, bool unfinishedOnly);
    // For OfflineMusic: songs that are here because of a playlist, not on their own account.
    void downloadForList(const QVariantList &songs);   // [{itemId, title}]
    void dropFromLists(const QStringList &itemIds);    // no playlist wants them now
    void listening(const QString &itemId, const QString &episodeId, double position, double duration);   // keepAheadMinutes

    Q_INVOKABLE void cancel(const QString &itemId, const QString &episodeId = {});
    Q_INVOKABLE void cancelAll();
    Q_INVOKABLE void remove(const QString &itemId, const QString &episodeId = {});
    Q_INVOKABLE bool isDownloaded(const QString &itemId, const QString &episodeId = {}) const;   // all of it
    Q_INVOKABLE bool isQueued(const QString &itemId, const QString &episodeId = {}) const;
    // [{from, to}] in seconds when only parts of it are here, else empty.
    Q_INVOKABLE QVariantList parts(const QString &itemId, const QString &episodeId = {}) const;
    // The server's item (expanded). A downloaded book that has got longer there gets its new tracks, as parts that aren't
    // here yet; `grew` follows. Books that are still being made do that.
    void follow(const QVariantMap &item);
    void refresh(const QString &itemId, const std::function<void()> &done);   // asks the server first; done() in any case
    // A downloaded book the way AbsClient::itemLoaded has it, or an empty map.
    Q_INVOKABLE QVariantMap offlineItem(const QString &itemId) const;
    bool pinned(const QString &itemId) const;   // downloaded on its own account
    // Player info (see PlayerEngine::load) for an item that is here at least partly, or an empty map. What is
    // missing has the server's address and a "path", for MediaStore::stream.
    QVariantMap localInfo(const QString &itemId, const QString &episodeId = {}) const;
    Q_INVOKABLE QString coverOf(const QString &itemId) const;   // the saved cover, or empty
    // Books made on this device (AudiobookMaker, ids "tts_…") are also on the server once uploaded. Its item id
    // for such a book (empty: not there, or on another server), and the way back (any other id stays as it is).
    Q_INVOKABLE QString serverId(const QString &itemId) const;
    QString localId(const QString &itemId) const;
    // Downloaded items as library entries, for browsing while offline.
    QVariantList offlineItems() const;

    QVariantList downloads() const { return m_done; }
    int count() const { return int(m_done.size()); }
    QVariantList queue() const;
    double activeProgress() const { return m_activeProgress; }
    bool waiting() const { return m_waiting; }
    qint64 bytesUsed() const { return m_bytesUsed; }
    int storageLimitMb() const { return m_limitMb; }
    void setStorageLimitMb(int mb);
    bool autoDeleteFinished() const { return m_autoDelete; }
    void setAutoDeleteFinished(bool on);
    int keepAheadMinutes() const { return m_keepAhead; }
    void setKeepAheadMinutes(int minutes);
    QString error() const { return m_error; }
    // Root of the offline media folders (other modules may add items there, then call scan()).
    QString rootPath() const { return m_root.path(); }
    void scan();

signals:
    void downloadsChanged();
    void grew(const QString &itemId);
    void queueChanged();
    void activeProgressChanged();
    void settingsChanged();
    void errorChanged();

private:
    struct File { QString id, name, src; QUrl url; double duration = 0, from = 0, to = 1; };   // src: address on Audiobookshelf
    struct Job {
        QString itemId, episodeId, title;
        double from = 0, to = -1;    // seconds; to < 0: everything
        bool pinned = true;
        int id = 0, tries = 0;
        QVariantMap meta;            // written to meta.json when complete
        QList<File> files;           // still to fetch
        int fileCount = 0;
    };

    static QString key(const QString &itemId, const QString &episodeId);
    QDir itemDir(const QString &k) const;
    QVariantMap readMeta(const QString &k) const;
    // The server's tracks as meta.json has them: the ones in `before` keep their files, new ones get a name of their own.
    static QVariantList tracksFor(const QVariantList &before, const QVariantList &there);
    static QVariantList joined(QVariantList parts);   // parts that overlap or nearly touch become one
    bool saveMeta(const QString &k, const QVariantMap &meta, QString *error = nullptr) const;
    void take(const QString &k);     // one folder into the lists below
    void rescan(const QString &k);
    void add(const QList<Job> &jobs);
    void startNext();
    void prepareItem(const QVariantMap &item);
    void prepareSong(const QVariantMap &spec);
    bool fits(qint64 size);
    void beginFiles();
    bool stillCurrent(int id) const;
    void fetchNextFile();
    void onFetched(const QString &id);
    void onTrouble(const QString &id, int tries);
    void onFailed(const QString &id, int status, const QString &message);
    void onUrlNeeded(const QString &id);
    void postpone();                 // the first job can't go on now: others first, then again
    void finishJob();
    void failJob(const QString &message);
    void saveQueue() const;
    void loadQueue();
    void setWaiting(bool on);
    void setError(const QString &e);

    AbsClient *m_abs;
    MediaStore *m_store;
    SongLookup m_song;
    QDir m_root;
    QList<Job> m_jobs;               // m_jobs.first() is active when m_active
    int m_lastJob = 0;
    bool m_active = false, m_waiting = false;
    QTimer m_later;                  // after postpone()
    double m_activeProgress = 0;
    mutable QHash<QString, QString> m_srcOf;   // MediaStore id -> address on Audiobookshelf, to renew it
    QVariantList m_done;
    QHash<QString, QPair<QString, QString>> m_onServer;   // server item id -> {local id, server}, for made books
    QHash<QString, qint64> m_sizes;  // folder -> bytes
    QSet<QString> m_whole;           // folders with everything in them
    qint64 m_bytesUsed = 0;
    int m_limitMb = 0, m_keepAhead = 0;
    bool m_autoDelete = false;
    QString m_error;
};
