// FetchClient: talks to the self-hosted tympanicz-fetch service (server/fetch): queue YouTube
// links, searches and playlist lists, import Spotify exports, follow playlists, answer the review
// list, take over the user's own music files. Polls the service every 2 s while a page shows it (active = true).
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <functional>

class QNetworkReply;

class FetchClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY configChanged)
    Q_PROPERTY(bool configured READ configured NOTIFY configChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QVariantList presets READ presets NOTIFY presetsChanged)          // [{id, label}]
    Q_PROPERTY(QVariantList jobs READ jobs NOTIFY jobsChanged)                   // newest first, with counts
    Q_PROPERTY(QVariantList jobItems READ jobItems NOTIFY jobItemsChanged)       // songs of openJobId
    Q_PROPERTY(int openJobId READ openJobId WRITE setOpenJobId NOTIFY jobItemsChanged)
    Q_PROPERTY(QVariantList review READ review NOTIFY reviewChanged)             // unsure matches + candidates
    Q_PROPERTY(QVariantList subscriptions READ subscriptions NOTIFY subscriptionsChanged)
    Q_PROPERTY(bool weekly READ weekly NOTIFY subscriptionsChanged)             // the service can follow ListenBrainz
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)              // last success note

public:
    explicit FetchClient(QObject *parent = nullptr);

    QString serverUrl() const { return m_url; }
    bool configured() const { return !m_url.isEmpty() && !m_token.isEmpty(); }
    bool active() const { return m_timer.isActive(); }
    void setActive(bool on);
    QVariantList presets() const { return m_presets; }
    QVariantList jobs() const { return m_jobs; }
    QVariantList jobItems() const { return m_jobItems; }
    int openJobId() const { return m_openJob; }
    void setOpenJobId(int id);
    QVariantList review() const { return m_review; }
    QVariantList subscriptions() const { return m_subs; }
    bool weekly() const { return m_weekly; }
    QString error() const { return m_error; }
    QString message() const { return m_message; }

    QString token() const { return m_token; }
    Q_INVOKABLE void configure(const QString &url, const QString &token);
    Q_INVOKABLE void refresh();
    // text: a link, a search / "Artist - Title", or several lines (a playlist list)
    Q_INVOKABLE void add(const QString &text, const QString &preset, const QString &playlist, bool cutNonMusic);
    Q_INVOKABLE void importListFile(const QUrl &file, const QString &preset, const QString &playlist);
    Q_INVOKABLE void importSpotifyFile(const QUrl &file, const QString &preset);
    Q_INVOKABLE void cancel(int jobId);
    Q_INVOKABLE void retry(int jobId);
    Q_INVOKABLE void choose(int itemId, const QString &videoId);
    Q_INVOKABLE void skip(int itemId);
    Q_INVOKABLE void subscribe(const QString &url, const QString &preset, const QString &playlist, double hours);
    // New music every week from ListenBrainz, for this ListenBrainz name (server/README.md). Never on by itself.
    Q_INVOKABLE void followWeekly(const QString &user, const QString &preset);
    Q_INVOKABLE void unsubscribe(int id);
    // The user's own files (FileAdder). done gets an empty text, or what went wrong.
    using Done = std::function<void(const QString &error)>;
    void checkUploads(const Done &done);          // can this server take files at all?
    QNetworkReply *uploadSong(const QString &path, const Done &done);
    void rescanMusic();                           // tells the music server to look for new songs

signals:
    void configChanged();
    void activeChanged();
    void presetsChanged();
    void jobsChanged();
    void jobItemsChanged();
    void reviewChanged();
    void subscriptionsChanged();
    void errorChanged();
    void messageChanged();

private:
    void request(const QByteArray &verb, const QString &path, const QVariantMap &body,
                 std::function<void(const QVariantMap &)> ok);
    QNetworkRequest requestTo(const QString &path) const;
    static QString whyFailed(QNetworkReply *reply, const QVariantMap &answer);
    void poll();
    bool readFile(const QUrl &file, QByteArray &out);
    void setError(const QString &e);
    void setMessage(const QString &m);

    QNetworkAccessManager m_net;
    QTimer m_timer;
    QString m_url, m_token, m_error, m_message;
    QVariantList m_presets, m_jobs, m_jobItems, m_review, m_subs;
    int m_openJob = 0;
    bool m_weekly = false;
};
