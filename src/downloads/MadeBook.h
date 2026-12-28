// MadeBook: an audiobook made on this device, as files in its own folder. meta.json is what every downloaded
// item has (DownloadManager) plus how much of the book is made; book.json keeps the text, so more chapters can
// be made at any time. Chapters are added one by one, in any order: a book is playable from its first one on.
//
// Extra keys in meta.json: chapterCount (chapters in the text), nextChapter (the last one made + 1), skipped (those
// before nextChapter that are not made), wanted (asked for, not made yet), voice
// (one of Read4U's or "preset:<name>", for those not made yet; empty = its audiobook voice), remake (> 0: a new version is
// begun in .making-<id> and replaces this one with that many chapters), firstPart (made before the book is ready),
// share (0..1 of the text that is made, without the skipped ones), nextChars (length of nextChapter), source (the file on
// this device it was made from) and shelf
// (ShelfUploader).
#pragma once

#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

class MadeBook
{
public:
    struct Text {
        QString lang, engine;            // lang: empty = the voice detects it
        QStringList titles;
        QList<QStringList> chapters;     // sentences
        void add(const QString &title, const QStringList &sentences);   // empty chapters are left out
        // Leaves out title page, contents, copyright page and web addresses that end several chapters. Only for a
        // new book: a made one counts its chapters by number.
        void dropFrontMatter();
        // Cuts chapters of more than about an hour into parts of half an hour: a PDF can call a whole novel one
        // chapter, and nothing of a chapter plays before all of it is spoken. Only for a new book, too.
        void splitLong();
    };

    explicit MadeBook(const QString &folder) : m_dir(folder) {}

    QVariantMap meta() const;            // empty if there is no such book
    // Changes some keys of meta.json; the file is replaced in one step.
    bool patch(const QVariantMap &changes) const;
    Text text() const;
    // Starts a book without audio. `meta`: itemId, title, author.
    bool create(const QVariantMap &meta, const Text &text) const;
    // A chapter is spoken: `file` in the folder, or empty if there was nothing to say. False if it is there already.
    bool addChapter(int chapter, const QString &file, double seconds) const;

    // The text next to the audio of chapters made before Tympanicz wrote it (docs/READ-ALONG.md), with estimated times.
    void addMissingText() const;

    QString coverPath() const { return m_dir + "/cover.jpg"; }
    bool saveCover(const QByteArray &image) const;   // any format Qt reads
    bool saveCover(const QImage &image) const;

    // Chapters to make first: everything before the first real chapter (title page, introduction, ...) and that one.
    static int firstPart(const Text &text, const QString &bookTitle);
    static bool partial(const QVariantMap &meta) { return meta.value("nextChapter").toInt() < meta.value("chapterCount").toInt(); }
    static QList<int> missing(const QVariantMap &meta);    // chapters that are not made
    static QList<int> numbers(const QVariant &list);
    static double startOf(const QVariantMap &meta, int chapter);   // where it begins, or would begin
    // The first chapter that is missing after this place (-1 = none), and how much there is to hear until then.
    static int nextAfter(const QVariantMap &meta, double place, double *left);
    static double wholeDuration(const QVariantMap &meta);   // an estimate while the book is partial
    static int chapterAt(const QVariantMap &meta, double seconds);
    // "003 The Mock Turtle.m4a": sorts right and reads well on the server too.
    static QString fileName(int chapter, const QString &title);
    static QString safeName(const QString &name);    // usable as a file or folder name everywhere

private:
    QString m_dir;
};
