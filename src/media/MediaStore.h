// MediaStore: the way in to the media module, on the main thread. Turns a player info's server addresses
// into buffered ones (stream), and fetches files or parts of them for downloads (fetch). What is streamed
// and what is downloaded are the same pieces: a download goes on from what was already buffered.
// The work happens in a thread of its own (MediaWorker), so a busy interface never makes playback stutter.
#pragma once

#include <QObject>
#include <QThread>
#include <QUrl>
#include <QVariantMap>

class MediaWorker;

class MediaStore : public QObject
{
    Q_OBJECT
    // How far ahead of the listener streaming reads, in minutes.
    Q_PROPERTY(int bufferMinutes READ bufferMinutes WRITE setBufferMinutes NOTIFY settingsChanged)

public:
    explicit MediaStore(QObject *parent = nullptr);
    ~MediaStore() override;

    // One id per audio file, the same for streaming and downloading. `variant`: another version, such as "aac".
    static QString idFor(const QString &itemId, const QString &episodeId, int track, const QString &variant = {});

    // `info` as PlayerEngine::load takes it, with every http(s) track address replaced by a local one that
    // buffers. Tracks may carry "path": where a partly downloaded file is.
    QVariantMap stream(const QVariantMap &info, const QString &variant = {});
    // Gets a song's start (or all of it) before it is its turn.
    void prepare(const QVariantMap &info, const QString &variant = {});

    // Fetches into `path`: all of the file, or the part from..to (0..1 of its playing time) when that is less.
    void fetch(const QString &id, const QString &path, const QUrl &url, double duration, double from = 0, double to = 1);
    void setUrl(const QString &id, const QUrl &url);   // the answer to urlNeeded(); empty: the same one again
    void stopFetching(const QString &id);              // what is there stays
    void forget(const QString &id);                    // before its files are deleted
    void networkIsBack();

    int bufferMinutes() const { return m_bufferMinutes; }
    void setBufferMinutes(int minutes);

signals:
    void settingsChanged();
    void fetchProgress(const QString &id, double fraction);
    void fetched(const QString &id, bool wholeFile);
    void fetchTrouble(const QString &id, int tries, const QString &message);
    void fetchFailed(const QString &id, int status, const QString &message);
    void urlNeeded(const QString &id);
    // Someone is listening to this and it has run out, waiting for the network (or goes on again).
    void stalled(const QString &id, bool on);

private:
    QThread m_thread;
    MediaWorker *m_worker;
    QString m_base;   // http://127.0.0.1:port/secret/
    int m_bufferMinutes;
};
