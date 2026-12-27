// AbsClient, part 2: bookmarks (also made offline), playlists (/api/playlists), collections and listening stats
// (/api/me/listening-stats), with stats summarised here so QML only displays them.
#include "AbsClient.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <algorithm>

QVariantList AbsClient::bookmarksFor(const QString &itemId) const
{
    QVariantList out;
    for (const QVariant &v : m_bookmarks)
        if (v.toMap().value("libraryItemId").toString() == itemId)
            out.append(v);
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("time").toDouble() < b.toMap().value("time").toDouble();
    });
    return out;
}

void AbsClient::addBookmark(const QString &itemId, double time, const QString &title)
{
    request("POST", "/api/me/item/" + itemId + "/bookmark", QJsonDocument(QJsonObject{{"time", int(time)}, {"title", title}}),
            [=](const QJsonDocument &doc) {
        dropBookmark(itemId, time);   // the server keeps one per second
        m_bookmarks.append(doc.object().toVariantMap());
        emit bookmarksChanged();
    }, [=, account = accountId()](int status, const QString &message) {
        status == 0 && account == accountId() ? keepBookmark(itemId, time, title, true) : setError(message);
    });
}

void AbsClient::removeBookmark(const QString &itemId, double time)
{
    request("DELETE", "/api/me/item/" + itemId + "/bookmark/" + QString::number(int(time)), {}, [=](const QJsonDocument &) {
        dropBookmark(itemId, time);
        emit bookmarksChanged();
    }, [=, account = accountId()](int status, const QString &message) {
        status == 0 && account == accountId() ? keepBookmark(itemId, time, {}, false) : setError(message);
    });
}

void AbsClient::dropBookmark(const QString &itemId, double time)
{
    m_bookmarks.removeIf([&](const QVariant &v) {
        const QVariantMap b = v.toMap();
        return b.value("libraryItemId").toString() == itemId && int(b.value("time").toDouble()) == int(time);
    });
}

void AbsClient::setBookmark(const QString &itemId, double time, const QString &title, bool on)
{
    dropBookmark(itemId, time);
    if (on)
        m_bookmarks.append(QVariantMap{{"libraryItemId", itemId}, {"time", int(time)}, {"title", title}});
}

void AbsClient::keepBookmark(const QString &itemId, double time, const QString &title, bool on)
{
    QVariantList kept = QSettings().value("abs/keptBookmarks").toList();
    kept.append(QVariantMap{{"account", accountId()}, {"itemId", itemId}, {"time", int(time)}, {"title", title}, {"on", on}});
    QSettings().setValue("abs/keptBookmarks", kept);
    setBookmark(itemId, time, title, on);
    emit bookmarksChanged();
}

void AbsClient::applyKeptBookmarks()
{
    for (const QVariant &v : QSettings().value("abs/keptBookmarks").toList()) {
        const QVariantMap b = v.toMap();
        if (b.value("account") == accountId())
            setBookmark(b.value("itemId").toString(), b.value("time").toDouble(), b.value("title").toString(), b.value("on").toBool());
    }
}

// In the order they were made. Any that fail to arrive are kept again.
void AbsClient::sendBookmarks()
{
    const QVariantList kept = QSettings().value("abs/keptBookmarks").toList();
    if (kept.isEmpty())
        return;
    QVariantList others;
    for (const QVariant &v : kept)
        if (v.toMap().value("account") != accountId())
            others.append(v);
    QSettings().setValue("abs/keptBookmarks", others);
    for (const QVariant &v : kept) {
        const QVariantMap b = v.toMap();
        if (b.value("account") != accountId())
            continue;
        const QString itemId = b.value("itemId").toString();
        if (b.value("on").toBool())
            addBookmark(itemId, b.value("time").toDouble(), b.value("title").toString());
        else
            removeBookmark(itemId, b.value("time").toDouble());
    }
}

void AbsClient::fetchPlaylists()
{
    request("GET", "/api/playlists", {}, [=](const QJsonDocument &doc) {
        m_playlists = doc.object().value("playlists").toArray().toVariantList();
        emit playlistsChanged();
    });
}

void AbsClient::createPlaylist(const QString &name, const QString &libraryId, const QString &itemId,
                               const QString &episodeId)
{
    QJsonArray items;
    if (!itemId.isEmpty()) {
        QJsonObject it{{"libraryItemId", itemId}};
        if (!episodeId.isEmpty())
            it.insert("episodeId", episodeId);
        items.append(it);
    }
    const QJsonObject body{{"libraryId", libraryId}, {"name", name}, {"items", items}};
    request("POST", "/api/playlists", QJsonDocument(body), [=](const QJsonDocument &) { fetchPlaylists(); });
}

void AbsClient::addToPlaylist(const QString &playlistId, const QString &itemId, const QString &episodeId)
{
    QJsonObject body{{"libraryItemId", itemId}};
    if (!episodeId.isEmpty())
        body.insert("episodeId", episodeId);
    request("POST", "/api/playlists/" + playlistId + "/item", QJsonDocument(body),
            [=](const QJsonDocument &) { fetchPlaylists(); });
}

void AbsClient::removeFromPlaylist(const QString &playlistId, const QString &itemId, const QString &episodeId)
{
    QString path = "/api/playlists/" + playlistId + "/item/" + itemId;
    if (!episodeId.isEmpty())
        path += '/' + episodeId;
    request("DELETE", path, {}, [=](const QJsonDocument &) { fetchPlaylists(); });
}

void AbsClient::deletePlaylist(const QString &playlistId)
{
    request("DELETE", "/api/playlists/" + playlistId, {}, [=](const QJsonDocument &) { fetchPlaylists(); });
}

QVariantList AbsClient::playlistEntries(const QVariantMap &playlist) const
{
    QVariantList out;
    // Playlists hold {libraryItemId, episodeId, libraryItem, episode}; collections hold "books" (items).
    const QVariantList items = playlist.contains("books") ? playlist.value("books").toList()
                                                          : playlist.value("items").toList();
    for (const QVariant &v : items) {
        const QVariantMap e = v.toMap();
        const QVariantMap item = e.contains("libraryItem") ? e.value("libraryItem").toMap() : e;
        const QVariantMap meta = item.value("media").toMap().value("metadata").toMap();
        const QVariantMap episode = e.value("episode").toMap();
        const QString author = meta.value("authorName").toString();
        out.append(QVariantMap{
            {"itemId", item.value("id")}, {"episodeId", e.value("episodeId").toString()},
            {"title", episode.isEmpty() ? meta.value("title") : episode.value("title")},
            {"author", author.isEmpty() ? meta.value("author").toString() : author}});
    }
    return out;
}

void AbsClient::fetchCollections(const QString &libraryId)
{
    request("GET", "/api/libraries/" + libraryId + "/collections?limit=0&minified=1", {}, [=](const QJsonDocument &doc) {
        emit collectionsLoaded(libraryId, doc.object().value("results").toArray().toVariantList());
    });
}

void AbsClient::fetchStats()
{
    request("GET", "/api/me/listening-stats", {}, [=](const QJsonDocument &doc) {
        const QJsonObject o = doc.object();
        const QJsonObject days = o.value("days").toObject();   // "YYYY-MM-DD" -> seconds
        const QDate today = QDate::currentDate();
        auto secondsOn = [&](const QDate &d) { return days.value(d.toString("yyyy-MM-dd")).toDouble(); };

        int streak = 0;
        for (QDate d = secondsOn(today) > 0 ? today : today.addDays(-1); secondsOn(d) > 0; d = d.addDays(-1))
            ++streak;   // today without listening yet doesn't break yesterday's streak

        QVariantList week;
        for (int i = 6; i >= 0; --i) {
            const QDate d = today.addDays(-i);
            week.append(QVariantMap{{"label", d.toString("ddd")}, {"seconds", secondsOn(d)}});
        }

        QVariantList top;
        const QJsonObject items = o.value("items").toObject();
        for (auto it = items.begin(); it != items.end(); ++it) {
            const QJsonObject item = it.value().toObject();
            const QJsonObject meta = item.value("mediaMetadata").toObject();
            top.append(QVariantMap{{"itemId", it.key()}, {"title", meta.value("title").toString()},
                                   {"author", meta.value("authorName").toString(meta.value("author").toString())},
                                   {"seconds", item.value("timeListening").toDouble()}});
        }
        std::sort(top.begin(), top.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value("seconds").toDouble() > b.toMap().value("seconds").toDouble();
        });
        if (top.size() > 10)
            top = top.mid(0, 10);

        m_stats = {{"totalTime", o.value("totalTime").toDouble()}, {"today", o.value("today").toDouble()},
                   {"streakDays", streak}, {"week", week}, {"top", top}};
        emit statsChanged();
    });
}
