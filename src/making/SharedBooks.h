// SharedBooks (QML: SharedBooks): the audiobooks that are made on one device, on all of them (docs/REMOTE-MAKING.md).
// This device tells which books it makes, with every chapter and how far it is, and what is in its book folder. It
// shows the same of the others, and leaves wishes for them: make these chapters, pause, go on. A wish that arrives
// here is input from outside: it is carried out only while MakeWorker is turned on, and only for a book, chapter or
// file that this device has listed itself.
#pragma once

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class AudiobookMaker;
class BookFolder;
class DownloadManager;
class MakeWorker;
class Read4USetup;
class ShelfUploader;
class SyncClient;

class SharedBooks : public QObject
{
    Q_OBJECT
    // Those of the other devices, by title: [{key, id, serverId, title, author, duration, made, count, progress (of the
    // chapter being made), working, stopped, problem, from (the device's name), online, takes (it carries out wishes),
    // here, chapters: [{title, seconds, state: "made", "making", "waiting", "asked" (it doesn't know yet) or ""}]}]
    Q_PROPERTY(QVariantList books READ books NOTIFY changed)
    // Files in the others' book folders: [{device, id, title, format, from, online, takes, asked}]
    Q_PROPERTY(QVariantList found READ found NOTIFY changed)

public:
    SharedBooks(SyncClient *sync, AudiobookMaker *maker, DownloadManager *downloads, BookFolder *folder, ShelfUploader *shelf,
                Read4USetup *r4u, MakeWorker *worker, QObject *parent = nullptr);

    QVariantList books() const { return m_books; }
    QVariantList found() const { return m_found; }
    // The same for one book, by its id on Audiobookshelf or the device that makes it. Also one that is made here.
    Q_INVOKABLE QVariantMap book(const QString &itemId) const;
    // what: "make" or "drop" (one chapter), "from" (it and all after it), "all", "pause", "resume"
    Q_INVOKABLE void ask(const QString &key, const QString &what, int chapter = -1);
    Q_INVOKABLE void makeFound(const QString &device, const QString &id);

    // As MakeRequests::growing, for the books of other devices.
    QVariantMap growing(const QString &itemId) const;
    void needNow(const QString &itemId);   // the listener has heard all of it

signals:
    void changed();
    void grown(const QString &itemId);
    void said(const QString &text);

private:
    void tell();                           // this device's books, as documents
    void look();                           // the others' documents
    void takeWishes();
    bool carryOut(const QVariantMap &wish);   // false: not now
    void wish(QVariantMap wish);
    QVariantMap shown(const QString &key, const QVariantMap &doc) const;

    SyncClient *m_sync;
    AudiobookMaker *m_maker;
    DownloadManager *m_downloads;
    BookFolder *m_folder;
    ShelfUploader *m_shelf;
    Read4USetup *m_r4u;
    MakeWorker *m_worker;
    QTimer m_soon;
    QString m_me;
    QHash<QString, QString> m_told;        // key -> what the document was made from
    QHash<QString, int> m_files;           // audiobook -> files it had when we last looked
    QVariantList m_books, m_found;
    qint64 m_wishedAt = 0;                 // when a wish arrived here last
};
