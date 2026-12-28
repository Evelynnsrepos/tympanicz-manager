// NavidromeSource, part 3: artist pages (albums, top songs, similar artists, a few lines about them) and
// songs that go with a song, for Autoplay. What is similar is the server's answer: it may ask outside
// services for it or a plugin of its own (docs/PRIVACY.md), and only knows songs of this library.
#include "NavidromeSource.h"

#include <QRegularExpression>
#include <algorithm>

void NavidromeSource::setArtist(const QVariantMap &values)
{
    m_artist.insert(values);
    emit artistChanged();
}

void NavidromeSource::openArtistOf(const QString &itemId, const QString &name)
{
    const int run = ++m_artistRun;
    m_artist = {{"name", name}, {"loading", true}};
    emit artistChanged();
    // The song knows its artist's id, also when two artists share a name.
    withSong(itemId, [=](const QVariantMap &song) {
        if (run == m_artistRun)
            openArtist(name, song.value("artistId").toString());
    }, [=] {
        if (run == m_artistRun)
            openArtist(name);
    });
}

void NavidromeSource::openArtist(const QString &name, const QString &id)
{
    const int run = ++m_artistRun;
    m_artist = {{"id", id}, {"name", name}, {"loading", true}};
    emit artistChanged();
    if (!id.isEmpty())
        return loadArtist(id, run);
    call("search3", {{"query", name}, {"artistCount", "50"}, {"albumCount", "0"}, {"songCount", "0"}}, [=](const QVariantMap &body) {
        if (run != m_artistRun)
            return;
        for (const QVariant &v : body.value("searchResult3").toMap().value("artist").toList())
            if (v.toMap().value("name").toString().compare(name, Qt::CaseInsensitive) == 0)
                return loadArtist(v.toMap().value("id").toString(), run);
        setArtist({{"loading", false}});   // no id: the page says so
    }, [=] {
        if (run == m_artistRun)
            setArtist({{"loading", false}});
    });
}

void NavidromeSource::loadArtist(const QString &id, int run)
{
    call("getArtist", {{"id", id}}, [=](const QVariantMap &body) {
        if (run != m_artistRun)
            return;
        const QVariantMap a = body.value("artist").toMap();
        const QString name = a.value("name").toString();
        QVariantList albums;
        for (const QVariant &v : a.value("album").toList())
            albums.append(albumEntry(v.toMap()));
        std::stable_sort(albums.begin(), albums.end(), [](const QVariant &x, const QVariant &y) {
            return x.toMap().value("year").toInt() > y.toMap().value("year").toInt();
        });
        setArtist({{"id", id}, {"name", name}, {"albums", albums}, {"loading", false},
                   {"cover", apiUrl("getCoverArt", {{"id", a.value("coverArt").toString()}, {"size", "400"}}).toString()}});
        call("getTopSongs", {{"artist", name}, {"count", "10"}}, [=](const QVariantMap &top) {
            QVariantList songs;
            for (const QVariant &v : top.value("topSongs").toMap().value("song").toList())
                songs.append(entryFor(v.toMap()));
            if (run == m_artistRun)
                setArtist({{"topSongs", songs}});
        });
        // Everything they are on, also other people's albums; the most played first.
        call("search3", {{"query", name}, {"songCount", "500"}, {"albumCount", "0"}, {"artistCount", "0"}}, [=](const QVariantMap &found) {
            if (run != m_artistRun)
                return;
            QVariantList theirs = found.value("searchResult3").toMap().value("song").toList();
            theirs.removeIf([&](const QVariant &v) {
                const QVariantMap s = v.toMap();
                const QVariantList credits = s.value("artists").toList() + s.value("albumArtists").toList();
                return s.value("artistId") != id && std::none_of(credits.begin(), credits.end(), [&](const QVariant &c) { return c.toMap().value("id") == id; });
            });
            std::stable_sort(theirs.begin(), theirs.end(), [](const QVariant &x, const QVariant &y) {
                return x.toMap().value("playCount").toInt() > y.toMap().value("playCount").toInt();
            });
            QVariantList songs;
            for (const QVariant &v : std::as_const(theirs))
                songs.append(entryFor(v.toMap()));
            setArtist({{"songs", songs}});
        });
    }, [=] {
        if (run == m_artistRun)
            setArtist({{"loading", false}});
    });
    // Slow the first time: the server may ask others.
    call("getArtistInfo2", {{"id", id}, {"count", "20"}, {"includeNotPresent", "false"}}, [=](const QVariantMap &body) {
        if (run != m_artistRun)
            return;
        const QVariantMap info = body.value("artistInfo2").toMap();
        QVariantList similar;
        for (const QVariant &v : info.value("similarArtist").toList()) {
            const QVariantMap a = v.toMap();
            similar.append(QVariantMap{{"id", a.value("id")}, {"title", a.value("name")},
                                       {"cover", apiUrl("getCoverArt", {{"id", a.value("coverArt").toString()}, {"size", "400"}}).toString()}});
        }
        static const QRegularExpression tags("<[^>]*>");
        setArtist({{"similar", similar}, {"about", info.value("biography").toString().remove(tags).trimmed()}});
    });
}

void NavidromeSource::similarTo(const QString &itemId, const QStringList &skip, int count, std::function<void(const QVariantList &)> done)
{
    withSong(itemId, [=](const QVariantMap &song) {
        const QString size = QString::number(count * 3), genre = song.value("genre").toString();   // some fall out again
        QList<SongCall> calls{{"getSimilarSongs", "similarSongs", {{"id", itemId.mid(3)}, {"count", size}}}};
        if (!genre.isEmpty())
            calls.append({"getRandomSongs", "randomSongs", {{"genre", genre}, {"size", size}}});
        calls.append({"getRandomSongs", "randomSongs", {{"size", size}}});
        collectSongs(calls, skip + QStringList{itemId}, song.value("artist").toString(), count, {}, done);
    }, [done] { done({}); });
}

// Asks one call after the other until there are enough songs.
void NavidromeSource::collectSongs(QList<SongCall> calls, const QStringList &skip, const QString &artist, int count, QVariantList found,
                                   std::function<void(const QVariantList &)> done)
{
    if (calls.isEmpty() || found.size() >= count)
        return done(found);
    const SongCall c = calls.takeFirst();
    call(c.method, c.params, [=](const QVariantMap &body) {
        QStringList have = skip;
        int same = 0;
        for (const QVariant &v : found) {
            have.append(v.toMap().value("itemId").toString());
            same += v.toMap().value("author") == artist;
        }
        QVariantList all = found;
        for (const QVariant &v : body.value(c.key).toMap().value("song").toList()) {
            const QVariantMap e = entryFor(v.toMap());
            const QString id = e.value("itemId").toString();
            // At most five of the same artist: a server that asks nobody else only finds those.
            if (all.size() >= count || have.contains(id) || (e.value("author") == artist && ++same > 5))
                continue;
            have.append(id);
            all.append(e);
        }
        collectSongs(calls, skip, artist, count, all, done);
    }, [=] { collectSongs(calls, skip, artist, count, found, done); });
}

// A search for nothing gives the whole library, 500 songs at a time.
void NavidromeSource::playedPage(int offset, QVariantList found, std::function<void(bool, const QVariantList &)> done)
{
    call("search3", {{"query", ""}, {"songCount", "500"}, {"songOffset", QString::number(offset)}, {"albumCount", "0"}, {"artistCount", "0"}},
         [=](const QVariantMap &body) {
        const QVariantList page = body.value("searchResult3").toMap().value("song").toList();
        QVariantList all = found;
        for (const QVariant &v : page) {
            const QVariantMap s = v.toMap();
            if (s.value("playCount").toInt() > 0)
                all.append(QVariantMap{{"itemId", "nd:" + s.value("id").toString()}, {"title", s.value("title")}, {"author", s.value("artist")},
                                       {"duration", s.value("duration")}, {"plays", s.value("playCount")}, {"created", s.value("created")}});
        }
        page.size() == 500 ? playedPage(offset + 500, all, done) : done(true, all);
    }, [done] { done(false, {}); });
}
