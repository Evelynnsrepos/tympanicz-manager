// AbsClient, part 2: playlists (/api/playlists), collections and listening stats
// (/api/me/listening-stats), with stats summarised here so QML only displays them.
#include "AbsClient.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <algorithm>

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
