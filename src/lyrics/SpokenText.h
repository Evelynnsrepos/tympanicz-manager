// SpokenText: the text of a made audiobook's chapter and when each sentence is read, kept as an .lrc file next to
// the audio (docs/READ-ALONG.md). Reads the timing `r4u synth --timing` reports, or estimates it.
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace SpokenText {

struct Line {
    double at = 0;   // seconds from the start of the chapter's audio
    QString text;
};

inline const char *const kEstimated = "[re:estimated]";   // a line in files whose times are not exact

QString fileFor(const QString &audio);   // "003 One.m4a" -> "003 One.lrc"
// What r4u wrote to stderr; empty from one that doesn't know --timing.
QList<Line> fromRead4U(const QByteArray &said);
// Times by the length of the sentences. `title`: spoken by Read4U before the text, with its pauses; else empty.
QList<Line> estimate(const QStringList &sentences, double seconds, const QString &title = {});
// The text files of an item, from Audiobookshelf's /api/items/<id>?expanded=1: name in the book's folder -> where to get it.
QHash<QString, QString> onServer(const QVariantMap &item);
bool save(const QString &audio, const QList<Line> &lines, bool estimated);

}
