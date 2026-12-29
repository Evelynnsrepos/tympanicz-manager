// MakeRequests (QML: MakeElsewhere): asks another device for an audiobook (docs/REMOTE-MAKING.md): one of the user's
// computers (MakeWorker there, through the sync server) or the server itself (BookTags). When the computer is off,
// or goes away before the book is whole, the server takes over; that is never silent: `warned` is emitted, and the
// job says so and can be stopped for as long as it runs. Jobs of the user's other devices are listed too. Also tells the player about books that are still growing.
#pragma once

#include <QObject>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

#include <functional>

class AbsClient;
class BookSender;
class SyncClient;

class MakeRequests : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList makers READ makers NOTIFY changed)          // [{id, name, online}], the user's computers
    Q_PROPERTY(QString target READ target WRITE setTarget NOTIFY changed)   // "here", "server" or a maker's id
    Q_PROPERTY(bool available READ available NOTIFY changed)            // signed in, so there is a choice at all
    Q_PROPERTY(QStringList voices READ voices NOTIFY changed)           // Read4U voices of `target`; the server tells them with its first book
    Q_PROPERTY(QVariantMap bookVoices READ bookVoices NOTIFY changed)   // of `target`, see Read4USetup; no `presets`: it can't make any
    Q_PROPERTY(QString voice READ voice WRITE setVoice NOTIFY changed)  // for new books there, "" = its own choice
    Q_PROPERTY(bool serverStepsIn READ serverStepsIn WRITE setServerStepsIn NOTIFY changed)   // when the computer is off
    // [{id, title, text, warning, state, progress, book, canStop, canUseServer, canWait, canMakeAll,
    // paused, voice, voices, itemId (of the ebook)}], newest first
    Q_PROPERTY(QVariantList jobs READ jobs NOTIFY changed)

public:
    struct Pace {   // ms; shorter in tests
        qint64 silent = 210000;   // a computer that has said nothing for this long is off
        qint64 answer = 180000;   // one that is on answers a request within this time
        qint64 decide = 12000;    // for the sync server to say whether the computer is on
    };

    MakeRequests(SyncClient *sync, AbsClient *abs, QObject *parent = nullptr);
    void setPace(const Pace &pace, int tickMs);
    // Where the listener is in a book on the server.
    void setPlaceOf(std::function<double(const QString &itemId)> f) { m_placeOf = std::move(f); }

    QVariantList makers() const;
    QString target() const;
    void setTarget(const QString &target);
    bool available() const;
    bool serverStepsIn() const { return m_stepsIn; }
    void setServerStepsIn(bool on);
    QStringList voices() const { return voicesOf(target()); }
    QVariantMap bookVoices() const;
    QString voice() const;
    void setVoice(const QString &voice);
    QVariantList jobs() const;

    Q_INVOKABLE void request(const QString &itemId, const QString &title, const QString &format);
    Q_INVOKABLE void requestFile(const QUrl &file, const QString &title);   // a PDF or EPUB on this device
    Q_INVOKABLE void stop(const QString &job);         // whoever makes it; what is finished stays
    Q_INVOKABLE void useServer(const QString &job);
    Q_INVOKABLE void waitForComputer(const QString &job);
    // Finished chapters stay; the one on its way goes on where it was, if Read4U there can say how far it is.
    Q_INVOKABLE void pause(const QString &id);
    Q_INVOKABLE void resume(const QString &id);
    Q_INVOKABLE void setJobVoice(const QString &id, const QString &voice);   // for what isn't made yet
    Q_INVOKABLE void makeAll(const QString &job);

    // A Read4U preset on the computer `target`: {name, quality, en, de}, or {name, remove: true}. Done when it is on.
    Q_INVOKABLE void changePreset(const QVariantMap &preset);

    // For a book that still gets longer: {files, whole, done}. Empty for any other.
    QVariantMap growing(const QString &itemId) const;

signals:
    void changed();
    void warned(const QString &job, const QString &text);   // the server took over
    void said(const QString &text);
    void grown(const QString &itemId);

private:
    void tick();
    void synced();
    void decide();                                     // new requests: is the computer on?
    void watchComputer(const QString &id, QVariantMap job);
    void watchServer(const QString &id, const QVariantMap &job);
    void toServer(const QString &id, QVariantMap job, const QString &warning);
    void askServer(const QString &id);
    void untag(const QString &id);
    void save(const QString &id, const QVariantMap &job);
    void change(const QString &id, const QVariantMap &changes);
    static bool paused(const QVariantMap &job, const QVariantMap &state);
    static QStringList voicesOf(const QString &target);
    bool mine(const QVariantMap &job) const { return job.value("by") == m_me; }
    bool isOn(const QString &maker) const;
    QVariantMap stateOf(const QString &id, const QVariantMap &job) const;
    void noticeGrowth(const QVariantMap &state);
    QString describe(const QVariantMap &job, const QVariantMap &state) const;

    SyncClient *m_sync;
    AbsClient *m_abs;
    BookSender *m_sender;
    std::function<double(const QString &)> m_placeOf;
    QTimer m_tick, m_decide;
    Pace m_pace;
    QString m_me;
    QSet<QString> m_asking;                            // jobs with a question to Audiobookshelf under way
    QSet<QString> m_wished;                            // other devices' jobs that were changed here
    QHash<QString, QVariantMap> m_seen;                // other devices' jobs on the server, as we saw them ourselves
    QHash<QString, int> m_files;                       // audiobook -> files it had when we last looked
    bool m_stepsIn = true;
};
