// NavidromeSource implementation: Subsonic REST calls (JSON, token auth) and the mapping of
// Subsonic albums/songs/playlists to the entries the queue, player and downloads use.
#include "NavidromeSource.h"

#include "core/HomeNetwork.h"
#include "core/SecretStore.h"

#include <QCryptographicHash>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QSettings>
#include <QUrlQuery>

namespace {
const QString kSecret = QStringLiteral("navidrome");   // "<salt>:<token>", as good as the password
}

NavidromeSource::NavidromeSource(QObject *parent) : QObject(parent)
{
    QSettings s;
    m_url = s.value("navidrome/url").toString();
    m_user = s.value("navidrome/user").toString();
    if (s.contains("navidrome/token")   // older versions kept it in the settings file
        && SecretStore::write(kSecret, s.value("navidrome/salt").toString() + ':' + s.value("navidrome/token").toString())) {
        s.remove("navidrome/salt");
        s.remove("navidrome/token");
    }
    const QString secret = m_url.isEmpty() ? QString() : SecretStore::read(kSecret);
    m_salt = secret.section(':', 0, 0);
    m_token = secret.section(':', 1);
#ifdef Q_OS_IOS
    m_transcode = s.value("navidrome/transcode", true).toBool();   // iOS can't play Opus files
#else
    m_transcode = s.value("navidrome/transcode", false).toBool();
#endif
    loadState();
}

QString NavidromeSource::tokenFor(const QString &password, const QString &salt)
{
    return QString::fromLatin1(QCryptographicHash::hash((password + salt).toUtf8(), QCryptographicHash::Md5).toHex());
}

void NavidromeSource::setTranscode(bool on)
{
    m_transcode = on;
    QSettings().setValue("navidrome/transcode", on);
    emit transcodeChanged();
}

QUrl NavidromeSource::apiUrl(const QString &method, const QList<QPair<QString, QString>> &params) const
{
    QUrl url(m_url + "/rest/" + method);
    QList<QPair<QString, QString>> all{{"u", m_user}, {"t", m_token}, {"s", m_salt},
                                       {"v", "1.16.1"}, {"c", "tympanicz"}, {"f", "json"}};
    all += params;
    QUrlQuery q;
    for (const auto &p : all)   // QUrlQuery leaves '&', '+' and '=' alone; encode values ourselves
        q.addQueryItem(p.first, QString::fromUtf8(QUrl::toPercentEncoding(p.second)));
    url.setQuery(q);
    return url;
}

void NavidromeSource::call(const QString &method, const QList<QPair<QString, QString>> &params,
                           std::function<void(const QVariantMap &)> ok, std::function<void()> fail)
{
    if (m_url.isEmpty() || m_token.isEmpty()) {
        setError(tr("Sign in to your music server first"));
        if (fail)
            fail();
        return;
    }
    QNetworkRequest req(apiUrl(method, params));
    req.setTransferTimeout(20000);
    QNetworkReply *reply = m_net.get(req);
    ++m_busy;
    emit busyChanged();
    connect(reply, &QNetworkReply::finished, this, [this, reply, ok, fail] {
        reply->deleteLater();
        --m_busy;
        emit busyChanged();
        const QVariantMap body = QJsonDocument::fromJson(reply->readAll()).toVariant().toMap()
                                     .value("subsonic-response").toMap();
        if (reply->error() != QNetworkReply::NoError && body.isEmpty()) {
            setError(tr("Music server: %1").arg(reply->errorString()));
            if (fail)
                fail();
            return;
        }
        if (body.value("status") != "ok") {
            setError(tr("Music server: %1").arg(body.value("error").toMap().value("message").toString()));
            if (fail)
                fail();
            return;
        }
        setError({});
        sendWaiting();   // the server is there
        ok(body);
    });
}

void NavidromeSource::signIn(const QString &url, const QString &user, const QString &password)
{
    QString u = url.trimmed();
    while (u.endsWith('/'))
        u.chop(1);
    if (!u.isEmpty())
        u = HomeNetwork::withScheme(u);
    const QString oldUrl = m_url, oldUser = m_user, oldSalt = m_salt, oldToken = m_token;
    m_url = u;
    m_user = user.trimmed();
    m_salt = QString::number(QRandomGenerator::global()->generate64(), 36);
    m_token = tokenFor(password, m_salt);
    call("ping", {}, [=](const QVariantMap &) {
        keepLogin(m_url != oldUrl || m_user != oldUser);
    }, [=] {   // wrong login or unreachable: nothing is saved, and an earlier login stays
        m_url = oldUrl;
        m_user = oldUser;
        m_salt = oldSalt;
        m_token = oldToken;
        emit accountChanged();
    });
}

void NavidromeSource::keepLogin(bool someoneElse)
{
    QSettings s;
    s.setValue("navidrome/url", m_url);
    s.setValue("navidrome/user", m_user);
    SecretStore::write(kSecret, m_salt + ':' + m_token);
    emit accountChanged();
    if (someoneElse)
        forgetState();
    sendWaiting();
    loadLiked();
    loadAlbums();
    loadPlaylists();
}

QJsonObject NavidromeSource::login() const
{
    return signedIn() ? QJsonObject{{"server", m_url}, {"username", m_user}, {"salt", m_salt}, {"token", m_token}} : QJsonObject();
}

void NavidromeSource::useLogin(const QJsonObject &login)
{
    const bool someoneElse = m_url != login.value("server").toString() || m_user != login.value("username").toString();
    m_url = login.value("server").toString();
    m_user = login.value("username").toString();
    m_salt = login.value("salt").toString();
    m_token = login.value("token").toString();
    keepLogin(someoneElse);
}

void NavidromeSource::signOut()
{
    SecretStore::remove(kSecret);
    m_token.clear();
    ++m_albumRun;
    m_albums.clear();
    m_playlists.clear();
    showSongs({}, {});
    ++m_artistRun;
    m_artist.clear();
    emit artistChanged();
    forgetState();
    emit albumsChanged();
    emit playlistsChanged();
    emit accountChanged();
}

void NavidromeSource::loadAlbums(const QString &sort)
{
    m_albumSort = sort;
    loadAlbumPage(sort, 0, ++m_albumRun);
}

QVariantMap NavidromeSource::albumEntry(const QVariantMap &a) const
{
    return {{"id", a.value("id")}, {"title", a.value("name")}, {"author", a.value("artist")},
            {"year", a.value("year")}, {"songCount", a.value("songCount")},
            {"cover", apiUrl("getCoverArt", {{"id", a.value("coverArt").toString()}, {"size", "400"}}).toString()}};
}

// The server gives at most 500 albums at a time.
void NavidromeSource::loadAlbumPage(const QString &sort, int offset, int run)
{
    call("getAlbumList2", {{"type", sort}, {"size", "500"}, {"offset", QString::number(offset)}},
         [=](const QVariantMap &body) {
        if (run != m_albumRun)
            return;   // sorted another way, or signed out, in the meantime
        if (offset == 0)
            m_albums.clear();
        const QVariantList page = body.value("albumList2").toMap().value("album").toList();
        for (const QVariant &v : page)
            m_albums.append(albumEntry(v.toMap()));
        emit albumsChanged();
        if (page.size() == 500 && sort != "random")
            loadAlbumPage(sort, offset + 500, run);
    });
}

void NavidromeSource::loadPlaylists()
{
    call("getPlaylists", {}, [this](const QVariantMap &body) {
        m_playlists.clear();
        for (const QVariant &v : body.value("playlists").toMap().value("playlist").toList()) {
            const QVariantMap p = v.toMap();
            m_playlists.append(QVariantMap{
                {"id", p.value("id")}, {"title", p.value("name")}, {"songCount", p.value("songCount")},
                {"cover", apiUrl("getCoverArt", {{"id", p.value("coverArt").toString()}, {"size", "400"}}).toString()}});
        }
        emit playlistsChanged();
    });
}

void NavidromeSource::songsOf(const QString &kind, const QString &id, std::function<void(bool, const QVariantList &)> done)
{
    const bool album = kind == "album";
    call(album ? "getAlbum" : "getPlaylist", {{"id", id}}, [=](const QVariantMap &body) {
        QVariantList out;
        for (const QVariant &v : body.value(album ? "album" : "playlist").toMap().value(album ? "song" : "entry").toList())
            out.append(entryFor(v.toMap()));
        done(true, out);
    }, [done] { done(false, {}); });
}

void NavidromeSource::openAlbum(const QString &id, const QString &title) { openList("album", id, title); }
void NavidromeSource::openPlaylist(const QString &id, const QString &title) { openList("playlist", id, title); }

void NavidromeSource::openList(const QString &kind, const QString &id, const QString &title)
{
    startSongs(title, kind, id);
    songsOf(kind, id, [=](bool ok, const QVariantList &songs) {
        if (ok && m_songsKind == kind && m_songsId == id)
            showSongs(title, songs, kind, id);
    });
}

// Shows which list is coming at once: the one before it goes away, and a late answer for that one is not shown.
void NavidromeSource::startSongs(const QString &title, const QString &kind, const QString &id)
{
    if (m_songsKind != kind || m_songsId != id)
        showSongs(title, {}, kind, id);
}

void NavidromeSource::search(const QString &query)
{
    const QString title = tr("Results for \"%1\"").arg(query);
    startSongs(title, {}, query);
    call("search3", {{"query", query}, {"songCount", "100"}, {"albumCount", "0"}, {"artistCount", "0"}},
         [=](const QVariantMap &body) {
        if (!m_songsKind.isEmpty() || m_songsId != query)
            return;
        QVariantList out;
        for (const QVariant &v : body.value("searchResult3").toMap().value("song").toList())
            out.append(entryFor(v.toMap()));
        showSongs(title, out, {}, query);
    });
}

void NavidromeSource::find(const QString &query, std::function<void(bool, const QVariantList &)> done)
{
    call("search3", {{"query", query}, {"songCount", "50"}, {"albumCount", "0"}, {"artistCount", "0"}},
         [this, done](const QVariantMap &body) {
        QVariantList out;
        for (const QVariant &v : body.value("searchResult3").toMap().value("song").toList())
            out.append(entryFor(v.toMap()));
        done(true, out);
    }, [done] { done(false, {}); });
}

QString NavidromeSource::coverFor(const QString &itemId) const
{
    return signedIn() ? apiUrl("getCoverArt", {{"id", itemId.mid(3)}, {"size", "600"}}).toString() : QString();
}

QVariantMap NavidromeSource::entryFor(const QVariantMap &song)
{
    const QString id = song.value("id").toString();
    m_known.insert(id, song);
    return {{"itemId", "nd:" + id}, {"episodeId", QString()}, {"title", song.value("title")},
            {"author", song.value("artist")}, {"album", song.value("album")}, {"duration", song.value("duration")},
            {"cover", apiUrl("getCoverArt", {{"id", song.value("coverArt").toString()}, {"size", "600"}}).toString()}};
}

void NavidromeSource::showSongs(const QString &title, const QVariantList &entries, const QString &kind, const QString &id)
{
    m_songsKind = kind;
    m_songsId = id;
    m_songs = entries;
    m_songsTitle = title;
    emit songsChanged();
}

void NavidromeSource::resolve(const QString &itemId, std::function<void(const QVariantMap &)> done)
{
    const QString id = itemId.mid(3);
    auto build = [this, itemId, id, done](const QVariantMap &song) {
        const QVariantMap e = entryFor(song);
        QList<QPair<QString, QString>> params{{"id", id}};
        if (m_transcode)
            params << qMakePair(QStringLiteral("format"), QStringLiteral("aac"))
                   << qMakePair(QStringLiteral("maxBitRate"), QStringLiteral("256"));
        const double duration = song.value("duration").toDouble();
        done({{"itemId", itemId}, {"episodeId", QString()}, {"title", e.value("title")}, {"author", e.value("author")},
              {"cover", e.value("cover")}, {"duration", duration}, {"currentTime", 0}, {"chapters", QVariantList()},
              {"replayGain", song.value("replayGain")},
              {"tracks", QVariantList{QVariantMap{{"url", apiUrl("stream", params)}, {"startOffset", 0},
                                                  {"duration", duration}}}}});
    };
    withSong(itemId, build, [done] { done({}); });
}

void NavidromeSource::withSong(const QString &itemId, std::function<void(const QVariantMap &)> ok, std::function<void()> fail)
{
    const QString id = itemId.mid(3);
    if (m_known.contains(id))
        return ok(m_known.value(id));
    call("getSong", {{"id", id}}, [ok](const QVariantMap &body) { ok(body.value("song").toMap()); }, fail);
}

void NavidromeSource::downloadSpec(const QString &itemId, std::function<void(const QVariantMap &)> done)
{
    withSong(itemId, [=](const QVariantMap &song) {
        const QVariantMap e = entryFor(song);
        done({{"itemId", itemId}, {"title", e.value("title")}, {"author", e.value("author")}, {"album", e.value("album")},
              {"duration", e.value("duration")}, {"size", song.value("size")}, {"mediaType", "music"},
              {"replayGain", song.value("replayGain")},
              {"ext", "." + song.value("suffix", "audio").toString()},
              {"url", apiUrl("download", {{"id", itemId.mid(3)}})}, {"cover", e.value("cover")}});
    }, [done] { done({}); });
}

void NavidromeSource::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit errorChanged();
}
