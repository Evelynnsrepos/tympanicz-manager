// ShelfUploader (QML: Shelf): puts books made on this device (MadeBook) on the user's Audiobookshelf server. Each
// gets its own folder in an audiobook library, so the server sees one real audiobook; chapters made later and
// changed covers follow into the same folder. meta.json remembers under "shelf" what is there: {server, library,
// folder, author, title, files, texts (the read-along text of the files), cover,
// chapters (how many the server lists), serverId},
// or {server, deleted} once someone deleted the item on the server: it is left alone then. Uploads go one file at a time and are retried when the server is back.
#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <functional>

class AbsClient;
class DownloadManager;
class QHttpMultiPart;
class QNetworkReply;

class ShelfUploader : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(QVariantList libraries READ libraries NOTIFY changed)   // the server's book libraries
    Q_PROPERTY(QString library READ library WRITE setLibrary NOTIFY changed)   // id; until chosen, the one for audiobooks
    Q_PROPERTY(QString status READ status NOTIFY changed)              // empty when all is well

public:
    ShelfUploader(AbsClient *abs, DownloadManager *downloads, QObject *parent = nullptr);

    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    QVariantList libraries() const;
    QString library() const;
    void setLibrary(const QString &id);
    QString status() const { return m_status; }

    // Asked before anything of a book is sent; false = not now, sync() asks again.
    void setMayUpload(std::function<bool(const QString &itemId)> f) { m_mayUpload = std::move(f); }
    void leaveAlone(const QString &itemId);   // someone else goes on with the book on the server
    void sync(const QString &itemId);   // a book's id on this device
    void syncAll();

signals:
    void changed();
    // The book is an item on the server now.
    void linked(const QString &itemId, const QString &serverId);
    // More of a linked book is there: other devices can play it.
    void grown(const QString &itemId);

private:
    using Done = std::function<void(int status, const QByteArray &body)>;   // status 0: no connection
    void send(const QString &path, QHttpMultiPart *form, const Done &done);
    void next();
    void begin(const QString &id);
    void chooseFolder(const QString &id, int attempt);
    void uploadFiles(const QString &id);
    void uploadOne(const QString &id, const QString &file);
    QString nextText(const QString &id) const;
    void replaceCover(const QString &id);
    void sendChapters(const QString &id);
    void deletedThere(const QString &id);
    void sent(const QString &id, const QVariantMap &shelf);
    void find(const QString &id, int attempt);   // the server's item for the folder
    void announce(const QString &id);            // has the server read a new file, then grown()
    void stop(int status);                       // something went wrong: say it, or wait for the connection
    void setStatus(const QString &s);
    QVariantMap shelfOf(const QString &id) const;
    bool saveShelf(const QString &id, const QVariantMap &shelf);
    QString folderOf(const QString &id) const;

    std::function<bool(const QString &)> m_mayUpload;
    AbsClient *m_abs;
    DownloadManager *m_downloads;
    QNetworkAccessManager m_net;
    QTimer m_retry;
    QStringList m_queue, m_searching;
    QHash<QString, qint64> m_newsAt;   // when a chapter was sent last, ms
    QString m_status;
    bool m_enabled = true, m_busy = false, m_admin = false;
};
