// SpotifySource implementation: Web API calls (bearer token from SpotifyAuth, one retry after a 401),
// paging through playlists and liked songs, and the Spotify Connect player endpoints.
#include "SpotifySource.h"

#include "SpotifyAuth.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QUrlQuery>

namespace {
const QString kApi = QStringLiteral("https://api.spotify.com/v1");

QString coverOf(const QVariantList &images)
{
    // Spotify lists images largest first; the middle one (~300 px) is plenty for rows and the bar.
    return images.isEmpty() ? QString() : images.value(qMin(1, int(images.size()) - 1)).toMap().value("url").toString();
}
}

SpotifySource::SpotifySource(QObject *parent) : QObject(parent), m_auth(new SpotifyAuth(this))
{
    m_poll.setInterval(3000);
    connect(&m_poll, &QTimer::timeout, this, &SpotifySource::refreshState);
    connect(m_auth, &SpotifyAuth::signedInChanged, this, [this] {
        emit accountChanged();
        if (signedIn()) {
            setError({});
            loadPlaylists();
        }
    });
    connect(m_auth, &SpotifyAuth::failed, this, &SpotifySource::setError);
}

bool SpotifySource::signedIn() const { return m_auth->signedIn(); }
QString SpotifySource::clientId() const { return m_auth->clientId(); }
QString SpotifySource::redirectUri() { return SpotifyAuth::redirectUri(); }

QVariantMap SpotifySource::entryFromTrack(const QVariantMap &t)
{
    if (t.value("type") != "track" || t.value("uri").toString().isEmpty())
        return {};   // podcast episodes and removed songs
    QStringList artists;
    for (const QVariant &a : t.value("artists").toList())
        artists << a.toMap().value("name").toString();
    const QVariantMap album = t.value("album").toMap();
    return {{"uri", t.value("uri")}, {"title", t.value("name")}, {"author", artists.join(", ")},
            {"album", album.value("name")}, {"cover", coverOf(album.value("images").toList())},
            {"duration", t.value("duration_ms").toDouble() / 1000.0}};
}

QVariantMap SpotifySource::playlistEntry(const QVariantMap &p)
{
    if (p.value("id").toString().isEmpty())
        return {};
    // The Feb 2026 API renamed the playlist's "tracks" summary to "items"; accept both.
    const QVariantMap count = p.contains("items") ? p.value("items").toMap() : p.value("tracks").toMap();
    return {{"id", p.value("id")}, {"uri", p.value("uri")}, {"title", p.value("name")},
            {"cover", coverOf(p.value("images").toList())}, {"songCount", count.value("total").toInt()}};
}

QVariantMap SpotifySource::stateFrom(const QVariantMap &player)
{
    const QVariantMap song = entryFromTrack(player.value("item").toMap());
    if (song.isEmpty())
        return {};
    QVariantMap s = song;
    s.insert("position", player.value("progress_ms").toDouble() / 1000.0);
    s.insert("playing", player.value("is_playing").toBool());
    s.insert("device", player.value("device").toMap().value("name"));
    s.insert("deviceId", player.value("device").toMap().value("id"));
    return s;
}

void SpotifySource::setWatching(bool on)
{
    if (on == m_poll.isActive())
        return;
    if (on && signedIn()) {
        m_poll.start();
        refreshState();
    } else {
        m_poll.stop();
    }
    emit watchingChanged();
}

void SpotifySource::signIn(const QString &clientId)
{
    setError({});
    m_auth->signIn(clientId);
}

void SpotifySource::signOut()
{
    m_auth->signOut();
    m_poll.stop();
    m_playlists.clear();
    m_songs.clear();
    m_now.clear();
    emit playlistsChanged();
    emit songsChanged();
    emit nowPlayingChanged();
}

void SpotifySource::call(const QByteArray &verb, const QString &path, const QVariantMap &body, Done done, bool retried)
{
    m_auth->withToken([=](const QString &token) {
        if (token.isEmpty()) {
            if (!signedIn())
                setError(tr("Sign in to Spotify first"));
            done(401, {});
            return;
        }
        QNetworkRequest req(QUrl(path.startsWith("http") ? path : kApi + path));
        req.setRawHeader("Authorization", "Bearer " + token.toUtf8());
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        req.setTransferTimeout(20000);
        const QByteArray data = body.isEmpty() ? QByteArray() : QJsonDocument::fromVariant(body).toJson(QJsonDocument::Compact);
        QNetworkReply *reply = m_net.sendCustomRequest(req, verb, data);
        ++m_busy;
        emit busyChanged();
        connect(reply, &QNetworkReply::finished, this, [=] {
            reply->deleteLater();
            --m_busy;
            emit busyChanged();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status == 401 && !retried) {
                m_auth->withToken([=](const QString &) { call(verb, path, body, done, true); }, true);
                return;
            }
            const QVariantMap json = QJsonDocument::fromJson(reply->readAll()).toVariant().toMap();
            if (status == 0) {
                setError(tr("Spotify: %1").arg(reply->errorString()));
                done(0, {});
                return;
            }
            done(status, json);
        });
    });
}

void SpotifySource::reportFailure(int status, const QVariantMap &body)
{
    const QString msg = body.value("error").toMap().value("message").toString();
    if (status == 403)
        setError(tr("Spotify refused this. Personal apps need Premium and your account listed under User Management, and can only open playlists you own or share. %1").arg(msg));
    else if (status == 429)
        setError(tr("Spotify asks to slow down; try again in a minute"));
    else if (status != 401 && status != 0)
        setError(tr("Spotify: %1").arg(msg.isEmpty() ? QString::number(status) : msg));
}

void SpotifySource::collect(const QString &path, const QString &listKey, std::function<QVariantMap(const QVariantMap &)> make,
                            QVariantList acc, std::function<void(const QVariantList &)> done)
{
    call("GET", path, {}, [=](int status, const QVariantMap &body) mutable {
        if (status != 200) {
            reportFailure(status, body);
            done(acc);
            return;
        }
        for (const QVariant &v : body.value(listKey).toList()) {
            const QVariantMap e = make(v.toMap());
            if (!e.isEmpty())
                acc << e;
        }
        const QString next = body.value("next").toString();
        if (!next.isEmpty() && acc.size() < kMaxItems)
            collect(next, listKey, make, acc, done);
        else
            done(acc);
    });
}

void SpotifySource::loadPlaylists()
{
    collect("/me/playlists?limit=50", "items", &SpotifySource::playlistEntry, {}, [this](const QVariantList &list) {
        m_playlists = list;
        emit playlistsChanged();
    });
}

namespace {
QVariantMap itemEntry(const QVariantMap &row)
{
    // Playlist rows hold the song under "item" since Feb 2026 ("track" before); liked songs under "track".
    return SpotifySource::entryFromTrack(row.contains("item") ? row.value("item").toMap() : row.value("track").toMap());
}
}

void SpotifySource::openPlaylist(const QString &id, const QString &title)
{
    collect("/playlists/" + id + "/items?limit=50", "items", itemEntry, {}, [=](const QVariantList &list) {
        setSongs(title, "spotify:playlist:" + id, list);
    });
}

void SpotifySource::openLiked()
{
    collect("/me/tracks?limit=50", "items", itemEntry, {}, [this](const QVariantList &list) {
        setSongs(tr("Liked songs"), {}, list);
    });
}

void SpotifySource::search(const QString &query)
{
    if (query.trimmed().isEmpty())
        return;
    QUrlQuery q;
    q.addQueryItem("q", QString::fromUtf8(QUrl::toPercentEncoding(query.trimmed())));
    q.addQueryItem("type", "track");
    q.addQueryItem("limit", "10");   // the most Spotify allows per page since Feb 2026
    call("GET", "/search?" + q.query(QUrl::FullyEncoded), {}, [=](int status, const QVariantMap &body) {
        if (status != 200) {
            reportFailure(status, body);
            return;
        }
        QVariantList list;
        for (const QVariant &v : body.value("tracks").toMap().value("items").toList())
            if (const QVariantMap e = entryFromTrack(v.toMap()); !e.isEmpty())
                list << e;
        setSongs(tr("“%1”").arg(query.trimmed()), {}, list);
    });
}

void SpotifySource::setSongs(const QString &title, const QString &contextUri, const QVariantList &songs)
{
    m_songsTitle = title;
    m_context = contextUri;
    m_songs = songs;
    emit songsChanged();
}

void SpotifySource::playSong(int index)
{
    const QVariantMap song = m_songs.value(index).toMap();
    if (song.isEmpty())
        return;
    if (!m_context.isEmpty()) {
        play({{"context_uri", m_context}, {"offset", QVariantMap{{"uri", song.value("uri")}}}});
        return;
    }
    QVariantList uris;   // no context (liked songs, search): send this song and what follows it
    for (int i = index; i < m_songs.size() && uris.size() < 100; ++i)
        uris << m_songs.at(i).toMap().value("uri");
    play({{"uris", uris}});
}

void SpotifySource::play(const QVariantMap &body, bool retried)
{
    const QString path = "/me/player/play" + (m_device.isEmpty() ? QString() : "?device_id=" + m_device);
    call("PUT", path, body, [=](int status, const QVariantMap &reply) {
        if (status / 100 == 2) {
            setError({});
            QTimer::singleShot(500, this, &SpotifySource::refreshState);
            return;
        }
        if (status != 404 || retried) {
            reportFailure(status, reply);
            return;
        }
        // No active device (or the remembered one went away): pick one Spotify knows about.
        call("GET", "/me/player/devices", {}, [=](int, const QVariantMap &d) {
            QString pick;
            for (const QVariant &v : d.value("devices").toList()) {
                const QVariantMap dev = v.toMap();
                if (pick.isEmpty() || dev.value("is_active").toBool())
                    pick = dev.value("id").toString();
            }
            if (pick.isEmpty()) {
                setError(tr("Open Spotify on your phone, computer or speaker first, then try again"));
                return;
            }
            m_device = pick;
            play(body, true);
        });
    });
}

void SpotifySource::togglePlay()
{
    if (m_now.value("playing").toBool()) {
        call("PUT", "/me/player/pause", {}, [this](int s, const QVariantMap &b) { if (s / 100 != 2) reportFailure(s, b); refreshState(); });
        return;
    }
    play({});
}

void SpotifySource::next()
{
    call("POST", "/me/player/next", {}, [this](int s, const QVariantMap &b) {
        if (s / 100 != 2) reportFailure(s, b);
        QTimer::singleShot(500, this, &SpotifySource::refreshState);
    });
}

void SpotifySource::previous()
{
    call("POST", "/me/player/previous", {}, [this](int s, const QVariantMap &b) {
        if (s / 100 != 2) reportFailure(s, b);
        QTimer::singleShot(500, this, &SpotifySource::refreshState);
    });
}

void SpotifySource::seek(double seconds)
{
    call("PUT", "/me/player/seek?position_ms=" + QString::number(qint64(seconds * 1000)), {},
         [this](int s, const QVariantMap &b) { if (s / 100 != 2) reportFailure(s, b); refreshState(); });
}

void SpotifySource::loadDevices()
{
    call("GET", "/me/player/devices", {}, [this](int status, const QVariantMap &body) {
        if (status != 200) {
            reportFailure(status, body);
            return;
        }
        m_devices.clear();
        for (const QVariant &v : body.value("devices").toList()) {
            const QVariantMap d = v.toMap();
            m_devices << QVariantMap{{"id", d.value("id")}, {"name", d.value("name")}, {"type", d.value("type")},
                                     {"active", d.value("is_active")}};
        }
        emit devicesChanged();
    });
}

void SpotifySource::useDevice(const QString &deviceId)
{
    m_device = deviceId;
    call("PUT", "/me/player", {{"device_ids", QVariantList{deviceId}}, {"play", m_now.value("playing").toBool()}},
         [this](int s, const QVariantMap &b) {
             if (s / 100 != 2) reportFailure(s, b);
             QTimer::singleShot(800, this, [this] { refreshState(); loadDevices(); });
         });
}

void SpotifySource::refreshState()
{
    if (!signedIn())
        return;
    call("GET", "/me/player", {}, [this](int status, const QVariantMap &body) {
        if (status != 200 && status != 204)
            return;   // polling stays quiet; actions report their own errors
        m_now = stateFrom(body);   // 204: nothing playing anywhere
        if (!m_now.value("deviceId").toString().isEmpty())
            m_device = m_now.value("deviceId").toString();
        emit nowPlayingChanged();
    });
}

void SpotifySource::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit errorChanged();
}
