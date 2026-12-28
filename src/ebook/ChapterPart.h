// ChapterPart: a chapter that was paused while Read4U spoke it: the audio up to the last whole sentence, kept in a
// file next to the book, so it goes on there later, also after a restart. Needs `r4u synth --timing`, which says when
// each sentence starts. The server does the same in server/read4u/parts.py.
#pragma once

#include "lyrics/SpokenText.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <utility>

struct ChapterPart {
    int next = 0;                      // the sentence to go on with; all of them = only saving is left
    int rate = 0;
    QList<SpokenText::Line> lines;     // when each spoken sentence starts
    QByteArray pcm;                    // 16-bit mono

    double seconds() const { return rate > 0 ? pcm.size() / 2.0 / rate : 0; }

    // Read4U joins and splits sentences its own way. The last of `lines` that starts together with one of
    // `sentences` and has everything before it in the first `seconds` of audio: {index in sentences, in lines},
    // {0, 0} if there is none.
    static std::pair<int, int> reached(const QStringList &sentences, const QList<SpokenText::Line> &lines, double seconds);

    // `text`: voice, title and sentences; a part of any other text is not used.
    bool save(const QString &file, const QStringList &text) const;
    static ChapterPart load(const QString &file, const QStringList &text);   // next = 0 if there is none
};
