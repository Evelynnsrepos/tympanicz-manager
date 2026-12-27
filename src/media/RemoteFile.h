// RemoteFile: one audio file on a server, kept on this device in pieces. Fetches what a reader needs right
// now first, then a stretch ahead of it, then what was asked for (all of it, or a part by time), picks up
// after lost connections and restarts, and becomes a plain file once every byte is there.
// Lives in the media thread (MediaStore).
#pragma once

#include <QDir>
#include <QFile>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <functional>

#include "ByteRanges.h"

class QNetworkAccessManager;
class QNetworkReply;

class RemoteFile : public QObject
{
    Q_OBJECT
public:
    // `path` is where the finished file goes. Until then: <path>.part with holes, and <path>.have saying what is there.
    RemoteFile(const QString &path, QNetworkAccessManager *net, QObject *parent = nullptr);
    ~RemoteFile() override;

    void setUrl(const QUrl &url);           // also after urlNeeded()
    void retryNow();                        // the network is back
    QString path() const { return m_path; }
    bool moveTo(const QString &path);       // from the stream cache to the downloads
    void setDuration(double seconds) { m_duration = seconds; }
    void setAhead(double seconds) { m_ahead = seconds; }

    // Everything, or the part between two places (0..1 of the playing time) plus what a player needs to open it.
    void wantAll();
    void wantPart(double from, double to);
    void stopWanting();
    bool satisfied() const { return m_goal == Nothing || m_goalDone; }
    double goalProgress() const;

    void setReader(int id, qint64 pos);
    void removeReader(int id);
    QByteArray read(qint64 pos, qint64 max);
    qint64 available(qint64 pos) const { return m_have.end(pos) - pos; }
    qint64 size() const { return m_size; }   // -1 until the server has said
    bool ended() const { return m_ended; }   // no size was given, and this was the last of it
    bool complete() const { return m_complete; }
    bool intact() const;                     // its files on disk are still there
    bool retrying() const { return m_retry.isActive(); }   // the server didn't answer
    bool untouched() const { return m_have.isEmpty() && m_size < 0; }

signals:
    void advanced();
    void goalReached();
    void aheadDone();                                      // everything up to the end is here: the next file can start
    void urlNeeded();                                      // the address was refused, probably an old login
    void trouble(int tries, const QString &message);       // server not reached; it goes on trying
    void failed(int status, const QString &message);       // no use trying again (-1: this device's disk)

private:
    enum Goal { Nothing, All, Part };
    void load();
    void saveHave();
    bool openData();
    void pump();
    bool planPart();                                       // true once m_wants is known
    bool needBytes(qint64 from, qint64 to);
    QPair<qint64, qint64> nextGap(bool *urgent) const;
    void start(qint64 from, qint64 to);
    void stopReply();
    void onHeaders();
    void onData();
    void onFinished();
    void later(const QString &message);
    void giveUp(int status, const QString &message);
    void finishFile();
    void checkGoal();
    qint64 aheadBytes() const;

    QString m_path;
    QNetworkAccessManager *m_net;
    QUrl m_url;
    QFile m_data;
    ByteRanges m_have;
    qint64 m_size = -1, m_unsaved = 0;
    QByteArray m_etag;
    double m_duration = 0, m_ahead = 600;

    Goal m_goal = Nothing;
    bool m_goalDone = false;
    double m_partFrom = 0, m_partTo = 1;
    QList<QPair<qint64, qint64>> m_wants;                  // Part: what to get, in order
    bool m_planned = false;
    QHash<int, qint64> m_readers;

    QPointer<QNetworkReply> m_reply;
    qint64 m_pos = 0, m_end = -1;                          // where the running request writes next, and stops
    bool m_checked = false;                                // its headers have been looked at
    QTimer m_retry;
    int m_tries = 0, m_refused = 0;
    bool m_ended = false, m_complete = false, m_failed = false;
};
