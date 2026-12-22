// PlaylistFile implementation: the three JSON shapes, and finding them inside the zip.
#include "PlaylistFile.h"

#include "core/ZipFile.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

namespace {
void addSong(QVariantList &songs, const QVariant &title, const QString &author, const QVariant &album, double ms = 0)
{
    const QString t = title.toString().trimmed();
    if (!t.isEmpty())
        songs.append(QVariantMap{{"title", t}, {"author", author}, {"album", album.toString()}, {"duration", ms / 1000}});
}
}

QVariantList PlaylistFile::fromJson(const QByteArray &json)
{
    const QVariantMap doc = QJsonDocument::fromJson(json).object().toVariantMap();
    const bool script = doc.value("format") == "tympanicz-import/1";   // tools/spotify-export
    QVariantList out;
    for (const QVariant &p : doc.value("playlists").toList()) {
        const QVariantMap pl = p.toMap();
        QVariantList songs;
        for (const QVariant &v : pl.value(script ? "tracks" : "items").toList()) {
            const QVariantMap t = script ? v.toMap() : v.toMap().value("track").toMap();
            if (script)
                addSong(songs, t.value("title"), t.value("artists").toStringList().join(", "), t.value("album"), t.value("durationMs").toDouble());
            else   // Playlist1.json; podcast episodes and local files have no track
                addSong(songs, t.value("trackName"), t.value("artistName").toString(), t.value("albumName"));
        }
        if (!songs.isEmpty())
            out.append(QVariantMap{{"name", pl.value("name")}, {"songs", songs}});
    }
    QVariantList liked;   // YourLibrary.json
    for (const QVariant &v : doc.value("tracks").toList())
        addSong(liked, v.toMap().value("track"), v.toMap().value("artist").toString(), v.toMap().value("album"));
    if (!liked.isEmpty())
        out.append(QVariantMap{{"name", QCoreApplication::translate("PlaylistFile", "Liked songs")}, {"songs", liked}});
    return out;
}

QVariantList PlaylistFile::read(const QString &path)
{
    const ZipFile zip(path);
    if (!zip.isReadable()) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? fromJson(f.readAll()) : QVariantList();
    }
    QStringList names = zip.names();
    std::sort(names.begin(), names.end());
    QVariantList out;
    for (const QString &n : names) {
        const QString base = n.section('/', -1);
        if ((base.startsWith("Playlist") && base.endsWith(".json")) || base == "YourLibrary.json")
            out += fromJson(zip.fileData(n));
    }
    return out;
}
