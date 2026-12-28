// ActionRules: which actions an item offers (docs/ui/INPUT.md §7, law A1: same item, same
// actions, everywhere), in the fixed menu order. Pure, so it has a unit test (tests/test_nav.cpp);
// ItemActions adds labels, icons and runs them.
#pragma once

#include <QStringList>
#include <QVariantMap>

namespace ActionRules {

// book, episode, show (a podcast: its episodes play, not the show), track (music server), youtube.
inline QString kindOf(const QVariantMap &item)
{
    const QString id = item.value("itemId").toString();
    if (id.startsWith("yt:")) return "youtube";
    if (id.startsWith("nd:")) return "track";
    if (!item.value("episodeId").toString().isEmpty()) return "episode";
    if (item.value("mediaType") == "podcast") return "show";
    return "book";
}

// Songs go to the mixed playlists on this device, books and episodes to Audiobookshelf playlists.
// shortcut: no "Edit trims" yet (no trim editor), and playlists
// keep their own buttons; add their keys here when those exist.
inline QStringList keysFor(const QVariantMap &item, bool online, bool downloaded, bool liked = false, bool finished = false)
{
    const QString kind = kindOf(item);
    if (kind == "show") return item.value("author").toString().isEmpty() ? QStringList{ "details" } : QStringList{ "goTo", "details" };
    const bool abs = kind == "book" || kind == "episode";
    QStringList k { "play", "playNext", "addToQueue" };
    if (!abs || online) k << "addToPlaylist";
    if (kind == "book" && item.value("ebook").toBool()) k << "read";
    if (kind == "track") k << (liked ? "unlike" : "like");
    if (kind != "youtube") k << (downloaded ? "removeDownload" : "download");
    if (abs) k << (finished ? "markUnplayed" : "markPlayed");
    if (kind != "youtube" && !item.value("author").toString().isEmpty()) k << "goTo";
    if (abs) k << "details";
    return k;
}

} // namespace ActionRules
