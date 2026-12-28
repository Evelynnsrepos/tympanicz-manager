// ComicBook: unpacks a comic archive (CBZ = ZIP, CBR = RAR) into a folder of numbered page images,
// in reading order. The kind is taken from the file itself, because many .cbr files are really ZIPs.
#pragma once

#include <QString>
#include <QStringList>

namespace ComicBook
{
bool isComic(const QString &ext);              // file ending, lower case: "cbz" or "cbr"
QString sortKey(const QString &name);          // orders "page 2" before "page 10"
// Writes the pages to dir (which exists) as 00001.jpg, 00002.png, ... Slow: call it off the main thread.
// Returns what went wrong, or an empty string.
QString unpack(const QString &file, const QString &dir);
QStringList pages(const QString &dir);         // full paths in reading order
}
