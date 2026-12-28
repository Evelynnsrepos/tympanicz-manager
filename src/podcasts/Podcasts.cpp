// Podcasts implementation: Audiobookshelf's podcast endpoints (/api/search/podcast, /api/podcasts,
// recent-episodes, episode-downloads) and which new episodes go to this device.
#include "podcasts/Podcasts.h"

#include "abs/AbsClient.h"
#include "downloads/DownloadManager.h"
#include "sync/ProgressSync.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>
#include <algorithm>

namespace {
constexpr int FirstEpisodes = 3;                    // fetched when subscribing
constexpr qint64 NewFor = 30 * 86400000LL;          // an episode is new for a month after it got to the server
constexpr int SlowMs = 60000;                       // the server asks the podcast's own server first

QString keepKey(const QString &itemId) { return "podcasts/keepNew/" + itemId; }

void newestFirst(QVariantList &episodes, const QString &field)
{
    std::stable_sort(episodes.begin(), episodes.end(), [&](const QVariant &a, const QVariant &b) {
        return a.toMap().value(field).toLongLong() > b.toMap().value(field).toLongLong();
    });
}

QString audioUrl(const QVariantMap &episode) { return episode.value("enclosure").toMap().value("url").toString(); }

QString folderName(QString title)
{
    title.replace(QRegularExpression(R"([/\\:*?"<>|\x00-\x1f])"), " ");
    title = title.simplified().left(120);
    while (title.startsWith('.'))
        title.remove(0, 1);
    while (title.endsWith('.') || title.endsWith(' '))   // Windows servers drop these
        title.chop(1);
    return title.trimmed();
}
}

Podcasts::Podcasts(AbsClient *abs, ProgressSync *sync, DownloadManager *downloads, QObject *parent)
    : QObject(parent), m_abs(abs), m_sync(sync), m_downloads(downloads)
{
    connect(abs, &AbsClient::aboutToSwitch, this, &Podcasts::forget);
    connect(abs, &AbsClient::librariesChanged, this, [this] {   // also after a restart and when the server is back
        if (!m_abs->loggedIn())
            forget();
        emit showsChanged();
        refresh();
    });
    connect(abs, &AbsClient::progressChanged, this, &Podcasts::rebuildRecent);
    connect(sync, &ProgressSync::pendingChanged, this, &Podcasts::rebuildRecent);
    m_refreshTimer.setInterval(30 * 60000);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Podcasts::refresh);
    m_refreshTimer.start();
    m_fetchTimer.setInterval(3000);
    connect(&m_fetchTimer, &QTimer::timeout, this, &Podcasts::lookAtFetching);
}

void Podcasts::forget()
{
    m_shows.clear();
    m_recentOf.clear();
    m_results.clear();
    m_fetching.clear();
    m_fetchTimer.stop();
    m_searching = false;
    m_error.clear();
    ++m_searchNr;
    setSubscribing({});
    emit showsChanged();
    emit resultsChanged();
    emit fetchingChanged();
    rebuildRecent();
}

bool Podcasts::canManage() const
{
    const QVariantList libraries = m_abs->libraries();
    return m_abs->isAdmin() && std::any_of(libraries.begin(), libraries.end(), [](const QVariant &l) {
        return l.toMap().value("mediaType") == "podcast";
    });
}

QStringList Podcasts::freshShows() const
{
    QStringList out;
    for (const QVariant &v : m_recent)
        out << v.toMap().value("itemId").toString();
    out.removeDuplicates();
    return out;
}

// ---- shows and new episodes ----

void Podcasts::refresh()
{
    if (!m_abs->loggedIn() || !m_abs->online())
        return;
    for (const QVariant &l : m_abs->libraries()) {
        if (l.toMap().value("mediaType") != "podcast")
            continue;
        const QString library = l.toMap().value("id").toString();
        m_abs->getJson("/api/libraries/" + library + "/items?limit=0&minified=1", [=](const QJsonDocument &doc) {
            m_shows.removeIf([&](const std::pair<const QString &, QVariant &> &s) { return s.second.toMap().value("libraryId") == library; });
            for (const QJsonValue &v : doc["results"].toArray()) {
                const QJsonValue media = v["media"], meta = media["metadata"];
                m_shows.insert(v["id"].toString(), QVariantMap{{"title", meta["title"].toString()}, {"feedUrl", meta["feedUrl"].toString()},
                                                               {"libraryId", library}, {"schedule", media["autoDownloadSchedule"].toString()},
                                                               {"subscribed", media["autoDownloadEpisodes"].toBool()}});
            }
            emit showsChanged();
        }, [](int, const QString &) {});
        // shortcut: only the 50 latest by date, so an old episode fetched into a big library isn't on the "new" shelf.
        m_abs->getJson("/api/libraries/" + library + "/recent-episodes?limit=50&page=0", [=](const QJsonDocument &doc) {
            QVariantList list;
            for (const QJsonValue &e : doc["episodes"].toArray())
                list.append(QVariantMap{{"itemId", e["libraryItemId"].toString()}, {"episodeId", e["id"].toString()},
                                        {"title", e["title"].toString()}, {"author", e["podcast"]["metadata"]["title"].toString()},
                                        {"duration", e["duration"].toDouble()}, {"published", e["publishedAt"].toDouble()},
                                        {"addedAt", e["addedAt"].toDouble()}});
            m_recentOf.insert(library, list);
            rebuildRecent();
            keepNew();
        }, [](int, const QString &) {});
    }
}

void Podcasts::rebuildRecent()
{
    const qint64 since = QDateTime::currentMSecsSinceEpoch() - NewFor;
    QVariantList list;
    for (const QVariantList &of : std::as_const(m_recentOf))
        for (const QVariant &v : of) {
            const QVariantMap e = v.toMap();
            if (e.value("addedAt").toLongLong() > since
                && !m_sync->place(e.value("itemId").toString(), e.value("episodeId").toString()).value("isFinished").toBool())
                list.append(e);
        }
    newestFirst(list, "published");
    if (list == m_recent)   // progress is saved every few seconds: leave the shelf alone
        return;
    m_recent = list;
    emit recentChanged();
}

bool Podcasts::keepsNew(const QString &itemId) const { return QSettings().contains(keepKey(itemId)); }

void Podcasts::setKeepsNew(const QString &itemId, bool on)
{
    if (on)   // what gets to the server from now on; "Download unheard episodes" is there for the rest
        QSettings().setValue(keepKey(itemId), QDateTime::currentMSecsSinceEpoch());
    else
        QSettings().remove(keepKey(itemId));
}

// Each episode once: a download the user removed doesn't come back.
void Podcasts::keepNew()
{
    QSettings settings;
    QHash<QString, qint64> latest;
    for (const QVariant &v : std::as_const(m_recent)) {
        const QVariantMap e = v.toMap();
        const QString itemId = e.value("itemId").toString(), episodeId = e.value("episodeId").toString();
        const qint64 added = e.value("addedAt").toLongLong();
        if (!keepsNew(itemId) || added <= settings.value(keepKey(itemId)).toLongLong())
            continue;
        latest[itemId] = qMax(latest.value(itemId), added);
        if (!m_downloads->isDownloaded(itemId, episodeId) && !m_downloads->isQueued(itemId, episodeId))
            m_downloads->download(itemId, episodeId, e.value("title").toString());
    }
    for (auto it = latest.cbegin(); it != latest.cend(); ++it)
        settings.setValue(keepKey(it.key()), it.value());
}

QVariantList Podcasts::episodes(const QVariantMap &item, const QString &filter) const
{
    const QString itemId = item.value("id").toString();
    QVariantList out;
    for (const QVariant &v : item.value("media").toMap().value("episodes").toList()) {
        const QVariantMap e = v.toMap();
        const QString id = e.value("id").toString();
        if ((filter == "unplayed" && m_sync->place(itemId, id).value("isFinished").toBool())
            || (filter == "downloaded" && !m_downloads->isDownloaded(itemId, id)))
            continue;
        out.append(QVariantMap{{"id", id}, {"title", e.value("title")}, {"published", e.value("publishedAt")},
                               {"duration", e.value("duration")}, {"description", e.value("description")}});
    }
    newestFirst(out, "published");
    return out;
}

// ---- finding and subscribing ----

void Podcasts::search(const QString &text)
{
    QString term = text.trimmed();
    if (term.startsWith("feed://", Qt::CaseInsensitive))
        term.replace(0, 4, "https");
    const int nr = ++m_searchNr;
    m_results.clear();
    m_error.clear();
    m_searching = !term.isEmpty();
    emit resultsChanged();
    if (term.isEmpty())
        return;
    const auto show = [=](const QVariantList &results, const QString &error) {
        if (nr != m_searchNr)
            return;   // another search was started meanwhile
        m_results = results;
        m_searching = false;
        m_error = !error.isEmpty() || !results.isEmpty() ? error : tr("No podcasts found.");
        emit resultsChanged();
    };
    if (term.startsWith("http://", Qt::CaseInsensitive) || term.startsWith("https://", Qt::CaseInsensitive)) {
        m_abs->postJson("/api/podcasts/feed", QJsonDocument(QJsonObject{{"rssFeed", term}}), [=](const QJsonDocument &doc) {
            const QJsonValue podcast = doc["podcast"], meta = podcast["metadata"];
            show({QVariantMap{{"title", meta["title"].toString()}, {"author", meta["author"].toString()},
                              {"count", podcast["episodes"].toArray().size()}, {"feedUrl", term}}}, {});
        }, [=](int, const QString &) { show({}, tr("Your server couldn't read a podcast at this address.")); }, SlowMs);
        return;
    }
    const QString country = QLocale::system().name().section('_', 1, 1).toLower();   // for the directory's order
    m_abs->getJson("/api/search/podcast?term=" + QString::fromUtf8(QUrl::toPercentEncoding(term))
                   + (country.size() == 2 ? "&country=" + country : QString()), [=](const QJsonDocument &doc) {
        QVariantList list;
        for (const QJsonValue &r : doc.array())
            if (!r["feedUrl"].toString().isEmpty())   // some shows play only in Apple's app
                list.append(QVariantMap{{"title", r["title"].toString()}, {"author", r["artistName"].toString()},
                                        {"count", r["trackCount"].toInt()}, {"feedUrl", r["feedUrl"].toString()}});
        show(list, {});
    }, [=](int, const QString &) { show({}, tr("Your server couldn't search for podcasts. Try again later.")); });
}

QString Podcasts::showWith(const QString &feedUrl) const
{
    for (auto it = m_shows.cbegin(); it != m_shows.cend(); ++it)
        if (it.value().toMap().value("feedUrl") == feedUrl)
            return it.key();
    return {};
}

void Podcasts::setSubscribing(const QString &feedUrl)
{
    if (feedUrl == m_subscribing)
        return;
    m_subscribing = feedUrl;
    emit subscribingChanged();
}

void Podcasts::subscribe(const QString &feedUrl, const QString &libraryId)
{
    if (!m_subscribing.isEmpty() || !canManage())
        return;
    const QString known = showWith(feedUrl);
    if (!known.isEmpty()) {
        setSubscribed(known, true);
        return;
    }
    QVariantMap library;
    for (const QVariant &l : m_abs->libraries()) {
        const QVariantMap lib = l.toMap();
        if (lib.value("mediaType") == "podcast" && (library.isEmpty() || lib.value("id") == libraryId))
            library = lib;
    }
    setSubscribing(feedUrl);
    m_abs->postJson("/api/podcasts/feed", QJsonDocument(QJsonObject{{"rssFeed", feedUrl}}), [=](const QJsonDocument &doc) {
        create(doc["podcast"].toObject().toVariantMap(), feedUrl, library);
    }, [=](int, const QString &) {
        setSubscribing({});
        emit said(tr("Your server couldn't read this podcast. Try again later."));
    }, SlowMs);
}

void Podcasts::create(const QVariantMap &feed, const QString &feedUrl, const QVariantMap &library)
{
    const QVariantMap meta = feed.value("metadata").toMap();
    const QVariantMap folder = library.value("folders").toList().value(0).toMap();
    const QString title = meta.value("title").toString().trimmed(), libraryId = library.value("id").toString();
    QString name = folderName(title);
    if (name.isEmpty())
        name = folderName(QUrl(feedUrl).host());
    const QString explicitly = meta.value("explicit").toString().toLower();   // "false" would count as true there
    const QVariantMap metadata{{"title", title.isEmpty() ? name : title}, {"author", meta.value("author")},
                               {"description", meta.value("description")}, {"feedUrl", feedUrl}, {"imageUrl", meta.value("image")},
                               {"genres", meta.value("categories")}, {"language", meta.value("language")}, {"type", meta.value("type")},
                               {"explicit", explicitly == "true" || explicitly == "yes" || explicitly == "explicit"}};
    // Without a schedule the server takes its own (hourly unless its admin changed that).
    const QVariantMap body{{"libraryId", libraryId}, {"folderId", folder.value("id")},
                           {"path", folder.value("fullPath").toString() + '/' + name},
                           {"media", QVariantMap{{"metadata", metadata}, {"autoDownloadEpisodes", true}}}};
    m_abs->postJson("/api/podcasts", QJsonDocument(QJsonObject::fromVariantMap(body)), [=](const QJsonDocument &doc) {
        const QString itemId = doc["id"].toString();
        setSubscribing({});
        m_shows.insert(itemId, QVariantMap{{"title", title}, {"feedUrl", feedUrl}, {"libraryId", libraryId}, {"subscribed", true}});
        emit showsChanged();
        QVariantList newest = feed.value("episodes").toList();
        newestFirst(newest, "publishedAt");
        askFor(itemId, newest.mid(0, FirstEpisodes));
        emit said(tr("Subscribed to %1. Your server is fetching the newest episodes.").arg(title));
        emit subscribed(itemId);
    }, [=](int, const QString &message) {
        setSubscribing({});
        emit said(message.contains("already exists") ? tr("Your server already has a podcast in a folder called %1.").arg(name)
                                                     : tr("Couldn't subscribe: %1").arg(message));
    }, SlowMs);
}

void Podcasts::setSubscribed(const QString &itemId, bool on)
{
    const QVariantMap show = m_shows.value(itemId).toMap();
    QJsonObject body{{"autoDownloadEpisodes", on}};
    if (on && show.value("schedule").toString().isEmpty())
        body.insert("autoDownloadSchedule", "0 * * * *");   // shows found by a scan can have none
    m_abs->patchJson("/api/items/" + itemId + "/media", QJsonDocument(body), [=](const QJsonDocument &) {
        QVariantMap now = m_shows.value(itemId).toMap();
        now.insert("subscribed", on);
        m_shows.insert(itemId, now);
        emit showsChanged();
        const QString title = show.value("title").toString();
        emit said(on ? tr("Subscribed to %1").arg(title) : tr("No more new episodes of %1. The ones you have stay.").arg(title));
    }, [this](int, const QString &message) { emit said(tr("Your server didn't take the change: %1").arg(message)); });
}

// ---- older episodes ----

void Podcasts::loadFeed(const QVariantMap &item)
{
    const QString itemId = item.value("id").toString();
    const QVariantMap media = item.value("media").toMap();
    QStringList have;
    for (const QVariant &v : media.value("episodes").toList())
        have << audioUrl(v.toMap()) << v.toMap().value("guid").toString();
    have.removeAll(QString());
    const QString feedUrl = media.value("metadata").toMap().value("feedUrl").toString();
    m_abs->postJson("/api/podcasts/feed", QJsonDocument(QJsonObject{{"rssFeed", feedUrl}}), [=](const QJsonDocument &doc) {
        QVariantList out;
        for (const QVariant &v : doc["podcast"]["episodes"].toArray().toVariantList()) {
            const QVariantMap e = v.toMap();
            if (!have.contains(audioUrl(e)) && !have.contains(e.value("guid").toString()))
                out.append(QVariantMap{{"title", e.value("title")}, {"published", e.value("publishedAt")}, {"duration", e.value("durationSeconds")},
                                       {"description", e.value("description")}, {"url", audioUrl(e)}, {"feed", e}});
        }
        newestFirst(out, "published");
        emit feedLoaded(itemId, out, {});
    }, [=](int, const QString &) { emit feedLoaded(itemId, {}, tr("Your server couldn't read the podcast's feed. Try again later.")); }, SlowMs);
}

void Podcasts::fetchEpisode(const QString &itemId, const QVariantMap &episode)
{
    askFor(itemId, {episode.value("feed")});
}

void Podcasts::askFor(const QString &itemId, const QVariantList &feedEpisodes)
{
    if (feedEpisodes.isEmpty())
        return;
    QStringList urls;
    for (const QVariant &v : feedEpisodes) {
        urls << audioUrl(v.toMap());
        m_fetching.insert(urls.last(), {itemId, v.toMap().value("title").toString()});
    }
    emit fetchingChanged();
    m_abs->postJson("/api/podcasts/" + itemId + "/download-episodes", QJsonDocument(QJsonArray::fromVariantList(feedEpisodes)),
                    [this](const QJsonDocument &) { m_fetchTimer.start(); }, [=](int, const QString &message) {
        for (const QString &url : urls)
            m_fetching.remove(url);
        emit fetchingChanged();
        emit said(tr("Your server didn't fetch the episode: %1").arg(message));
    });
}

// The server works through its list one by one. What is no longer on it has arrived, or failed.
void Podcasts::lookAtFetching()
{
    QHash<QString, QHash<QString, QStringList>> asked;   // library -> show -> audio addresses
    for (auto it = m_fetching.cbegin(); it != m_fetching.cend(); ++it)
        asked[m_shows.value(it->first).toMap().value("libraryId").toString()][it->first] << it.key();
    if (asked.isEmpty())
        m_fetchTimer.stop();
    for (auto lib = asked.cbegin(); lib != asked.cend(); ++lib)
        m_abs->getJson("/api/libraries/" + lib.key() + "/episode-downloads", [this, shows = lib.value()](const QJsonDocument &doc) {
            QStringList busy{doc["currentDownload"]["url"].toString()};
            for (const QJsonValue &d : doc["queue"].toArray())
                busy << d["url"].toString();
            for (auto show = shows.cbegin(); show != shows.cend(); ++show) {
                QStringList done;
                for (const QString &url : show.value())
                    if (!busy.contains(url) && m_fetching.remove(url))
                        done << url;
                if (!done.isEmpty())
                    fetched(show.key(), done);
            }
        }, [](int, const QString &) {});   // the timer asks again
}

void Podcasts::fetched(const QString &itemId, const QStringList &urls)
{
    emit fetchingChanged();
    m_abs->getJson("/api/items/" + itemId + "?expanded=1", [=](const QJsonDocument &doc) {
        QStringList have;
        for (const QJsonValue &e : doc["media"]["episodes"].toArray())
            have << e["enclosure"]["url"].toString();
        const auto missing = std::count_if(urls.begin(), urls.end(), [&](const QString &u) { return !have.contains(u); });
        if (missing > 0)
            emit said(tr("Your server couldn't fetch %n episode(s) of %1.", "", int(missing)).arg(doc["media"]["metadata"]["title"].toString()));
        emit episodesChanged(itemId);
        refresh();
    }, [](int, const QString &) {});
}
