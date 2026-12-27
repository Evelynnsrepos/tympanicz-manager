// FileSorter implementation: file types, grouping by folder and album tag, and the audiobook-or-music guess.
#include "FileSorter.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

namespace
{
bool endsIn(const QString &path, const QStringList &types) { return types.contains(QFileInfo(path).suffix().toLower()); }

// The number in a folder called "CD 2" or "Disc 02", or 0.
int discOf(const QString &path)
{
    static const QRegularExpression rx("^(?:cd|dis[ck])[ _-]*(\\d{1,2})$", QRegularExpression::CaseInsensitiveOption);
    return rx.match(QFileInfo(path).dir().dirName()).captured(1).toInt();
}

QString folderOf(const QString &path)
{
    const QString dir = QFileInfo(path).path();
    return discOf(path) ? QFileInfo(dir).path() : dir;
}

QString nameOf(const QString &path) { return QFileInfo(path).completeBaseName().replace('_', ' ').simplified(); }

// Signs of an audiobook: its file type, its genre, its folder's name, or simply how long it is.
bool soundsLikeABook(const QList<FileSorter::File> &files)
{
    static const QRegularExpression words("audio ?book|h(ö|oe)r(buch|spiel)|spoken|speech", QRegularExpression::CaseInsensitiveOption
                                                                                          | QRegularExpression::UseUnicodePropertiesOption);
    double seconds = 0;
    QSet<QString> artists;
    for (const FileSorter::File &f : files) {
        if (f.path.endsWith(".m4b", Qt::CaseInsensitive) || f.genre.contains(words)
            || (f.fromFolder && QFileInfo(f.path).path().contains(words)))
            return true;
        seconds += f.seconds;
        artists.insert(f.artist);
    }
    if (seconds / files.size() > 15 * 60)
        return true;
    return seconds > 3 * 3600 && artists.size() < 3;   // more artists: a folder full of songs
}
}

bool FileSorter::isAudio(const QString &path)
{
    // What both Audiobookshelf and tympanicz-fetch (uploads.py) take.
    return endsIn(path, {"mp3", "m4a", "m4b", "flac", "ogg", "oga", "opus", "wav", "aac", "wma", "aif", "aiff"});
}
bool FileSorter::isEbook(const QString &path) { return endsIn(path, {"pdf", "epub", "mobi", "azw3", "cbz", "cbr"}); }
bool FileSorter::isImage(const QString &path) { return endsIn(path, {"jpg", "jpeg", "png", "webp"}); }

QList<FileSorter::Group> FileSorter::sort(const QList<File> &files)
{
    QMap<QString, QList<File>> audio;   // key: folder and album, so one drop can hold several books
    for (const File &f : files) {
        if (!isAudio(f.path))
            continue;
        QString key = folderOf(f.path) + '\n' + f.album;
        if (f.album.isEmpty() && f.path.endsWith(".m4b", Qt::CaseInsensitive))
            key = f.path;   // mostly a whole book by itself
        audio[key].append(f);
    }
    QList<Group> out;
    QHash<QString, QList<int>> inFolder;   // dropped folder -> its audio groups
    for (QList<File> &list : audio) {
        std::sort(list.begin(), list.end(), [](const File &a, const File &b) { return a.path < b.path; });
        const File &first = list.first();
        Group g;
        g.kind = soundsLikeABook(list) ? "audiobook" : "music";
        g.title = !first.album.isEmpty() ? first.album
            : list.size() > 1 ? QFileInfo(folderOf(first.path)).fileName()
            : !first.title.isEmpty() ? first.title : nameOf(first.path);
        for (const File &f : list) {
            g.files.append(f.path);
            g.size += QFileInfo(f.path).size();
            if (g.author.isEmpty())
                g.author = f.artist;
        }
        if (first.fromFolder)
            inFolder[folderOf(first.path)].append(int(out.size()));
        out.append(g);
    }
    for (const File &f : files) {
        const bool ebook = isEbook(f.path);
        if (!ebook && !isImage(f.path))
            continue;
        const QList<int> beside = f.fromFolder ? inFolder.value(folderOf(f.path)) : QList<int>();
        if (beside.size() == 1 && out[beside.first()].kind == "audiobook")
            out[beside.first()].extras.append(f.path);
        else if (ebook)
            out.append({"ebook", nameOf(f.path), {}, {f.path}, {}, QFileInfo(f.path).size()});
    }
    return out;
}

QStringList FileSorter::uploadNames(const QStringList &paths)
{
    QStringList out;
    QSet<QString> used;
    for (const QString &path : paths) {
        const QFileInfo f(path);
        const int disc = discOf(path);
        const QString wanted = (disc ? QString("CD%1 ").arg(disc, 2, 10, QChar('0')) : QString()) + f.fileName();
        QString name = wanted;
        for (int n = 2; used.contains(name.toLower()); ++n)
            name = QString("%1 (%2).%3").arg(QFileInfo(wanted).completeBaseName()).arg(n).arg(f.suffix());
        used.insert(name.toLower());
        out.append(name);
    }
    return out;
}
