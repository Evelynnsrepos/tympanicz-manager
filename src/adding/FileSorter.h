// FileSorter: decides what dropped files are. Pure (no network, no player), unit-tested. Audio files that belong
// together become one group, guessed to be an audiobook or music; every ebook is its own group.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace FileSorter
{
struct File {
    QString path;
    bool fromFolder = false;                 // came with a dropped folder, so its neighbours belong to it
    QString title, artist, album, genre;     // audio tags, empty when unknown
    double seconds = 0;
};
struct Group {
    QString kind;            // "audiobook", "ebook" or "music"
    QString title, author;   // guesses, the user can change them
    QStringList files;       // sorted
    QStringList extras;      // cover pictures and a PDF or EPUB that came with an audiobook
    qint64 size = 0;         // of files
};

bool isAudio(const QString &path);
bool isEbook(const QString &path);
bool isImage(const QString &path);
QList<Group> sort(const QList<File> &files);
// Audiobookshelf puts a book's files in one folder, so files of "CD 2" get that in their name.
// One name for each path, none twice.
QStringList uploadNames(const QStringList &paths);
}
