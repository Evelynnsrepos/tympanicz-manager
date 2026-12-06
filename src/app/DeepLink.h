// DeepLink: the `tympanicz://<kind>/<id>` addresses every detail view has (docs/ui/MAP.md §5):
// item, album, artist, author, series, playlist, and the places (home, library, music, ...).
// Pure functions, so the parser has a unit test (tests/test_nav.cpp).
#pragma once

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

namespace DeepLink {

inline const QStringList &kinds()
{
    static const QStringList k { "item", "album", "artist", "author", "series", "narrator", "playlist", "place" };
    return k;
}

// {kind, id} for a valid address, an empty map otherwise. "tympanicz://library" is {place, library}.
inline QVariantMap parse(const QString &address)
{
    const QUrl url(address.trimmed());
    if (!url.isValid() || url.scheme() != "tympanicz" || url.host().isEmpty())
        return {};
    const QString kind = url.host();
    const QString id = url.path(QUrl::FullyDecoded).mid(1);   // drop the leading '/'
    if (id.isEmpty() && !kinds().contains(kind))
        return { { "kind", "place" }, { "id", kind } };
    if (!kinds().contains(kind) || id.isEmpty() || id.contains('/'))
        return {};
    return { { "kind", kind }, { "id", id } };
}

inline QString make(const QString &kind, const QString &id)
{
    if (kind == "place")
        return "tympanicz://" + id;
    return "tympanicz://" + kind + "/" + QString::fromUtf8(QUrl::toPercentEncoding(id));
}

} // namespace DeepLink
