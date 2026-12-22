// SongMatch: picks the entry that is the wanted song from search results (library or YouTube).
// Pure functions, unit-tested in tests/test_mixes.cpp. Songs are {title, author, album?, duration?}.
#pragma once

#include <QVariantList>
#include <QVariantMap>

namespace SongMatch {
QString plain(const QString &text);         // lower case, no accents, brackets, "- Remastered" or punctuation
QString query(const QVariantMap &want);     // search words: first artist and title
// Best match, or an empty map. The library must have the same title; YouTube titles may carry extra words.
QVariantMap fromLibrary(const QVariantMap &want, const QVariantList &found);
QVariantMap fromYouTube(const QVariantMap &want, const QVariantList &found);
}
