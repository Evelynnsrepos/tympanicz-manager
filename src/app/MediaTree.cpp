// MediaTree implementation: which server or folder each menu comes from, and what a pick or a search plays.
#include "MediaTree.h"

#include "abs/AbsClient.h"
#include "downloads/DownloadManager.h"
#include "library/LibraryModel.h"
#include "library/MixPlaylists.h"
#include "library/OfflineMusic.h"
#include "player/ChannelMixer.h"
#include "sources/NavidromeSource.h"
#include "sync/Handoff.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <algorithm>

namespace {
constexpr QChar kSep = '\t';
QVariantMap menu(const QString &id, const QString &title, const QString &subtitle = {}, const QString &cover = {})
{
    return {{"id", id}, {"title", title}, {"subtitle", subtitle}, {"cover", cover}, {"playable", false}};
}
bool isSong(const QString &itemId) { return ChannelMixer::kindOf(itemId, {}) == "music"; }
}

MediaTree::MediaTree(const Sources &from, QObject *parent) : QObject(parent), m_from(from) {}

// Started by the car, the app is still signing in when the first menu is asked for.
void MediaTree::when(std::function<bool()> ready, std::function<void()> then)
{
    if (ready())
        return then();
    auto *t = new QTimer(this);
    t->setInterval(250);
    connect(t, &QTimer::timeout, this, [t, ready, then, left = 40]() mutable {
        if (!ready() && --left > 0)
            return;
        t->stop();
        t->deleteLater();
        then();
    });
    t->start();
}

void MediaTree::children(const QString &id, Answer done)
{
    const QString kind = id.section(kSep, 0, 0), rest = id.section(kSep, 1);
    if (kind == "continue") {
        inProgress(done);
    } else if (kind == "books") {
        when([this] { return !m_from.abs->loggedIn() || !m_from.abs->online() || !m_from.abs->libraries().isEmpty(); }, [this, done] {
            const QVariantList libs = m_from.abs->libraries();
            if (libs.isEmpty() || !m_from.abs->online())
                return done(true, downloaded());
            if (libs.size() == 1)
                return library(libs.first().toMap().value("id").toString(), done);
            QVariantList rows;
            for (const QVariant &v : libs)
                rows.append(menu("library" + QString(kSep) + v.toMap().value("id").toString(), v.toMap().value("name").toString()));
            done(true, rows);
        });
    } else if (kind == "library") {
        library(rest, done);
    } else if (kind == "podcast") {
        episodes(rest, done);
    } else if (kind == "music") {
        QVariantList rows;
        if (m_from.navidrome->signedIn())
            rows = {menu("liked", tr("Liked songs")), menu("playlists", tr("Playlists")), menu("albums", tr("Albums"))};
        if (!m_from.mixes->playlists().isEmpty())
            rows.append(menu("mixes", tr("Mixes")));
        if (m_from.offline->songCount() > 0)
            rows.append(menu("all", tr("On this phone")));
        done(true, rows);
    } else if (kind == "albums" || kind == "playlists") {
        const bool albums = kind == "albums";
        const auto list = [this, albums] { return albums ? m_from.navidrome->albums() : m_from.navidrome->playlists(); };
        if (list().isEmpty())
            albums ? m_from.navidrome->loadAlbums() : m_from.navidrome->loadPlaylists();
        when([this, list] { return !list().isEmpty() || !m_from.navidrome->busy(); }, [this, albums, list, done] {
            QVariantList rows;
            for (const QVariant &v : list()) {
                const QVariantMap l = v.toMap();
                rows.append(menu((albums ? "album" : "playlist") + QString(kSep) + l.value("id").toString(), l.value("title").toString(),
                                 l.value("author").toString(), l.value("cover").toString()));
            }
            done(!rows.isEmpty() || m_from.navidrome->error().isEmpty(), rows);
        });
    } else if (kind == "mixes") {
        QVariantList rows;
        for (const QVariant &v : m_from.mixes->playlists())
            rows.append(menu("mix" + QString(kSep) + v.toMap().value("id").toString(), v.toMap().value("name").toString(), {},
                             v.toMap().value("cover").toString()));
        done(true, rows);
    } else if (kind == "downloads") {
        QVariantList rows;
        for (const QVariant &v : m_from.offline->lists()) {
            const QVariantMap l = v.toMap();
            rows.append(menu("saved" + QString(kSep) + l.value("kind").toString() + kSep + l.value("id").toString(),
                             l.value("title").toString(), {}, l.value("cover").toString()));
        }
        if (m_from.offline->songCount() > 0)
            rows.append(menu("all", tr("All songs")));
        done(true, rows + downloaded());
    } else {
        songs(id, [this, id, done](bool ok, const QVariantList &entries) {
            QVariantList rows;
            for (const QVariant &e : entries)
                rows.append(playable(e.toMap(), id));
            done(ok, rows);
        });
    }
}

void MediaTree::songs(const QString &id, Answer done)
{
    const QString kind = id.section(kSep, 0, 0), rest = id.section(kSep, 1);
    // The server is away: what is saved of the list still plays.
    const auto orSaved = [this, kind, rest, done](bool ok, const QVariantList &entries) {
        const QVariantList saved = ok ? QVariantList() : m_from.offline->songs(kind, rest);
        done(ok || !saved.isEmpty(), ok ? entries : saved);
    };
    if (kind == "liked") {
        m_from.navidrome->loadLiked(orSaved);
    } else if (kind == "album" || kind == "playlist") {
        m_from.navidrome->songsOf(kind, rest, orSaved);
    } else if (kind == "mix") {
        QVariantList entries = m_from.mixes->songs(rest);
        entries.removeIf([](const QVariant &e) { return e.toMap().value("wanted").toBool(); });
        done(true, entries);
    } else if (kind == "saved") {
        done(true, m_from.offline->songs(rest.section(kSep, 0, 0), rest.section(kSep, 1)));
    } else if (kind == "all") {
        done(true, m_from.offline->songs("all"));
    } else {
        done(false, {});
    }
}

QVariantMap MediaTree::playable(const QVariantMap &entry, const QString &in) const
{
    const QString itemId = entry.value("itemId").toString(), episodeId = entry.value("episodeId").toString();
    const QString saved = m_from.downloads->coverOf(itemId);
    QVariantMap row{{"id", QStringList{"play", itemId, episodeId, in}.join(kSep)}, {"title", entry.value("title")},
                    {"subtitle", entry.value("author")}, {"playable", true}, {"cover", saved.isEmpty() ? entry.value("cover") : saved}};
    if (!isSong(itemId)) {
        const QVariantMap p = m_from.abs->progressFor(itemId, episodeId);
        row.insert("progress", p.value("isFinished").toBool() ? 1.0 : p.value("progress").toDouble());
        if (row.value("cover").toString().isEmpty())
            row.insert("cover", m_from.abs->coverUrl(itemId));
    }
    return row;
}

// One of Audiobookshelf's library items: a book, or a podcast with its episodes below it.
QVariantMap MediaTree::item(const QVariantMap &it, const QString &in) const
{
    const QString id = it.value("id").toString();
    const QVariantMap meta = it.value("media").toMap().value("metadata").toMap();
    const QString title = meta.value("title").toString();
    const QString author = meta.value(meta.contains("authorName") ? "authorName" : "author").toString();
    const QVariantMap episode = it.value("recentEpisode").toMap();
    if (!episode.isEmpty())
        return playable({{"itemId", id}, {"episodeId", episode.value("id")}, {"title", episode.value("title")}, {"author", title}}, in);
    if (it.value("mediaType") == "podcast")
        return menu("podcast" + QString(kSep) + id, title, author, m_from.abs->coverUrl(id));
    return playable({{"itemId", id}, {"title", title}, {"author", author}}, in);
}

void MediaTree::library(const QString &libraryId, Answer done)
{
    m_from.abs->getJson("/api/libraries/" + libraryId + "/items?limit=0&minified=1&sort=media.metadata.title", [this, done](const QJsonDocument &doc) {
        QVariantList rows;
        for (const QVariant &v : doc.object().value("results").toArray().toVariantList()) {
            const QVariantMap media = v.toMap().value("media").toMap();
            if (v.toMap().value("mediaType") == "podcast" || !media.contains("numTracks") || media.value("numTracks").toInt() > 0)   // not ebooks
                rows.append(item(v.toMap(), "books"));
        }
        done(true, rows);
    }, [this, done](int, const QString &) { done(true, downloaded()); });
}

void MediaTree::episodes(const QString &itemId, Answer done)
{
    m_from.abs->getJson("/api/items/" + itemId + "?expanded=1", [this, itemId, done](const QJsonDocument &doc) {
        const QVariantMap media = doc.object().value("media").toObject().toVariantMap();
        QVariantList list = media.value("episodes").toList(), rows;
        std::stable_sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value("publishedAt").toLongLong() > b.toMap().value("publishedAt").toLongLong();
        });
        for (const QVariant &v : std::as_const(list))
            rows.append(playable({{"itemId", itemId}, {"episodeId", v.toMap().value("id")}, {"title", v.toMap().value("title")},
                                  {"author", media.value("metadata").toMap().value("title")}}, "podcast" + QString(kSep) + itemId));
        done(true, rows);
    }, [done](int, const QString &) { done(false, {}); });
}

// What this or another device played last, then every book and podcast that is begun.
void MediaTree::inProgress(Answer done)
{
    QVariantList rows;
    QStringList there;
    for (const QVariant &v : m_from.handoff->offers()) {
        const QVariantMap o = v.toMap();
        there.append(o.value("itemId").toString());
        rows.append(QVariantMap{{"id", "take" + QString(kSep) + o.value("channel").toString()}, {"title", o.value("title")},
                                {"subtitle", o.value("author")}, {"cover", o.value("cover")}, {"playable", true}});
    }
    if (!m_from.abs->loggedIn())
        return done(true, rows);
    m_from.abs->getJson("/api/me/items-in-progress?limit=50", [this, rows, there, done](const QJsonDocument &doc) mutable {
        for (const QVariant &v : doc.object().value("libraryItems").toArray().toVariantList())
            if (!there.contains(v.toMap().value("id").toString()))
                rows.append(item(v.toMap(), "continue"));
        done(true, rows);
    }, [rows, done](int, const QString &) { done(true, rows); });
}

QVariantList MediaTree::downloaded() const
{
    QVariantList rows;
    for (const QVariant &v : m_from.downloads->downloads()) {
        const QVariantMap d = v.toMap();
        if (!isSong(d.value("itemId").toString()) && !d.value("tracks").toList().isEmpty())
            rows.append(playable(d, "downloads"));
    }
    return rows;
}

void MediaTree::play(const QString &id)
{
    if (id.startsWith("take" + QString(kSep)))
        return m_from.handoff->take(id.section(kSep, 1));
    const QString itemId = id.section(kSep, 1, 1), episodeId = id.section(kSep, 2, 2);
    if (itemId.isEmpty())
        return;
    if (!isSong(itemId))
        return emit playItem(itemId, episodeId);
    songs(id.section(kSep, 3), [this, itemId](bool, const QVariantList &entries) {
        for (int i = 0; i < entries.size(); ++i)
            if (entries[i].toMap().value("itemId") == itemId)
                return emit playList(entries, i);
        emit playItem(itemId, {});
    });
}

void MediaTree::playLast()
{
    const QVariantList offers = m_from.handoff->offers();
    const auto newest = std::max_element(offers.begin(), offers.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("at").toLongLong() < b.toMap().value("at").toLongLong();
    });
    if (newest != offers.end())
        m_from.handoff->take(newest->toMap().value("channel").toString());
}

// shortcut: books are only looked for in the library that was open last, ask every library if people miss that.
void MediaTree::search(const QString &words)
{
    if (words.trimmed().isEmpty())
        return playLast();
    const QVariantMap book = m_from.library->search(words, 1).value(0).toMap();
    if (book.value("title").toString().startsWith(words.trimmed(), Qt::CaseInsensitive) || (!book.isEmpty() && !m_from.navidrome->signedIn()))
        return emit playItem(book.value("itemId").toString(), {});
    m_from.navidrome->find(words, [this, book](bool, const QVariantList &found) {
        if (!found.isEmpty())
            emit playList(found, 0);
        else if (!book.isEmpty())
            emit playItem(book.value("itemId").toString(), {});
    });
}
