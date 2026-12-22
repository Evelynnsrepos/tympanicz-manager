// PlaylistFile: reads playlists (song names only) from Spotify's "Download your data" zip, one of the
// JSON files inside it, or the JSON written by tools/spotify-export. Nothing is fetched from Spotify.
#pragma once

#include <QVariantList>

namespace PlaylistFile {
// [{name, songs: [{title, author, album, duration}]}]; duration is seconds, 0 when not known.
QVariantList fromJson(const QByteArray &json);
QVariantList read(const QString &path);   // empty when there are no playlists in the file
}
