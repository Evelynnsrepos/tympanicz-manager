// BookTags: asking the user's server (server/read4u/asked.py) for an audiobook: tags on the ebook in Audiobookshelf,
// and its answer, which is a tag too. Any other tag of the book stays as it is.
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

class AbsClient;

namespace BookTags {

struct Ask {
    bool all = false, paused = false;
    QString voice;       // one of the server's Read4U voices, empty = its own choice
    // Going on with an audiobook that a computer has begun: its item, how many chapters it has, and of how many.
    QString audiobook;
    int made = 0, count = 0;
};

QStringList with(const QStringList &tags, const Ask &ask);
QStringList without(const QStringList &tags);
// {state: "asked" | "making" | "ready" | "paused" | "done" | "failed" | "" (nobody asks), made, count, book, duration, whole, why, voices: those to choose from,
// wish: {all, paused, voice} as the tags have it}
QVariantMap read(const QStringList &tags);

using Done = std::function<void(int status)>;   // 200, or what the server said, 0 = not reached
void ask(AbsClient *abs, const QString &ebook, const Ask &ask, const Done &done);
void clear(AbsClient *abs, const QString &ebook, const Done &done);
void look(AbsClient *abs, const QString &ebook, const std::function<void(int status, const QVariantMap &state)> &done);

}
