// MakeWorker (QML: MakeForOthers): this computer makes audiobooks that the user's other devices ask for, when the
// user has turned that on. It says every minute that it is there, takes the requests meant for it (JobDocs), lets
// AudiobookMaker speak and ShelfUploader deliver, stays an hour ahead of the listener, and reports back.
// A request is input from outside: only the id of a book on the Audiobookshelf server we are signed in to counts, and
// the name of a voice or preset that Read4U here has. Another device can also make a preset out of Read4U's voices here;
// Read4USetup checks every value.
// Without a fresh sync it stops working, because the server may have taken over the book meanwhile.
#pragma once

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class AbsClient;
class AudiobookMaker;
class DownloadManager;
class Read4USetup;
class ShelfUploader;
class SyncClient;

class MakeWorker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)

public:
    MakeWorker(SyncClient *sync, AbsClient *abs, AudiobookMaker *maker, DownloadManager *downloads, ShelfUploader *shelf,
               Read4USetup *r4u, QObject *parent = nullptr);

    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);

signals:
    void enabledChanged();

private:
    void tick();
    bool inTouch() const;                                // synced a moment ago
    void sayHello();
    void takePresets();
    void work(const QString &job, const QVariantMap &wish);
    void follow(const QString &book, const QString &serverId);
    QString voiceFor(const QVariantMap &wish) const;     // empty = Read4U's audiobook voice
    bool pausedHere(const QString &job, const QVariantMap &wish) const;
    void letGo(const QString &job);                      // stopped by the other device, or taken over by the server
    void report(const QString &job, QVariantMap state);
    QVariantMap metaOf(const QString &book) const;

    SyncClient *m_sync;
    AbsClient *m_abs;
    AudiobookMaker *m_maker;
    DownloadManager *m_downloads;
    ShelfUploader *m_shelf;
    Read4USetup *m_r4u;
    QTimer m_tick;
    QString m_me;
    QHash<QString, qint64> m_followed;                   // book -> when we last looked where the listener is
    qint64 m_helloAt = 0, m_voicesAt = 0;
    bool m_enabled = false;
};
