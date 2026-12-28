// Podcasts (`Podcasts` in QML): subscriptions on the user's Audiobookshelf server. Finds shows, subscribes (the
// server adds the show and looks for new episodes by itself), lets the server fetch older episodes, knows which
// episodes are new, and keeps new ones on this device for the shows where that is on.
#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

class AbsClient;
class DownloadManager;
class ProgressSync;

class Podcasts : public QObject
{
    Q_OBJECT
    // Audiobookshelf lets only admins add shows and fetch episodes. Also needs a podcast library there.
    Q_PROPERTY(bool canManage READ canManage NOTIFY showsChanged)
    Q_PROPERTY(QVariantMap shows READ shows NOTIFY showsChanged)            // itemId -> {title, feedUrl, libraryId, subscribed}
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)        // unplayed, newest first: {itemId, episodeId, title, author, duration, published}
    Q_PROPERTY(QStringList freshShows READ freshShows NOTIFY recentChanged) // the shows of those
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)     // of search(): {title, author, count, feedUrl}
    Q_PROPERTY(bool searching READ searching NOTIFY resultsChanged)
    Q_PROPERTY(QString error READ error NOTIFY resultsChanged)
    Q_PROPERTY(QString subscribing READ subscribing NOTIFY subscribingChanged)   // the feed being added now
    Q_PROPERTY(QStringList fetching READ fetching NOTIFY fetchingChanged)   // audio addresses the server is fetching

public:
    Podcasts(AbsClient *abs, ProgressSync *sync, DownloadManager *downloads, QObject *parent = nullptr);

    bool canManage() const;
    QVariantMap shows() const { return m_shows; }
    QVariantList recent() const { return m_recent; }
    QStringList freshShows() const;
    QVariantList results() const { return m_results; }
    bool searching() const { return m_searching; }
    QString error() const { return m_error; }
    QString subscribing() const { return m_subscribing; }
    QStringList fetching() const { return m_fetching.keys(); }

    Q_INVOKABLE void refresh();                       // shows and new episodes from the server
    Q_INVOKABLE void search(const QString &text);     // a name, or the address of a feed
    // The library is the first podcast library unless libraryId is one. Asks for the newest episodes as well.
    Q_INVOKABLE void subscribe(const QString &feedUrl, const QString &libraryId = {});
    Q_INVOKABLE void setSubscribed(const QString &itemId, bool on);   // off: the show and its episodes stay
    Q_INVOKABLE QString showWith(const QString &feedUrl) const;       // its item id, or empty

    // Episodes of a show as Abs.itemLoaded gives it, newest first. filter: "", "unplayed" or "downloaded".
    Q_INVOKABLE QVariantList episodes(const QVariantMap &item, const QString &filter = {}) const;
    Q_INVOKABLE void loadFeed(const QVariantMap &item);   // -> feedLoaded: the ones the server doesn't have
    Q_INVOKABLE void fetchEpisode(const QString &itemId, const QVariantMap &episode);   // one of those

    Q_INVOKABLE bool keepsNew(const QString &itemId) const;   // this device downloads new episodes of it
    Q_INVOKABLE void setKeepsNew(const QString &itemId, bool on);

signals:
    void showsChanged();
    void recentChanged();
    void resultsChanged();
    void subscribingChanged();
    void fetchingChanged();
    void subscribed(const QString &itemId);
    void episodesChanged(const QString &itemId);   // the server has fetched some
    void feedLoaded(const QString &itemId, const QVariantList &episodes, const QString &error);
    void said(const QString &text);                // for a toast

private:
    void forget();            // another account
    void setSubscribing(const QString &feedUrl);
    void rebuildRecent();
    void keepNew();
    void create(const QVariantMap &feed, const QString &feedUrl, const QVariantMap &library);
    void askFor(const QString &itemId, const QVariantList &feedEpisodes);
    void lookAtFetching();
    void fetched(const QString &itemId, const QStringList &urls);

    AbsClient *m_abs;
    ProgressSync *m_sync;
    DownloadManager *m_downloads;
    QVariantMap m_shows;
    QHash<QString, QVariantList> m_recentOf;    // library id -> as `recent`, with addedAt
    QVariantList m_recent, m_results;
    QHash<QString, QPair<QString, QString>> m_fetching;   // audio address -> {itemId, title}
    QString m_error, m_subscribing;
    bool m_searching = false;
    int m_searchNr = 0;
    QTimer m_refreshTimer, m_fetchTimer;
};
