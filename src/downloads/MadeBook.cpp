// MadeBook implementation: reading and writing meta.json and book.json, which chapters come first, covers.
#include "MadeBook.h"

#include "lyrics/SpokenText.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSaveFile>

namespace {
constexpr int kShortSection = 1500;   // characters, under two minutes: a dedication or a list, not a chapter
constexpr int kTooLong = 60000;       // over an hour. The server cuts the same way (server/read4u/make_books.py)
constexpr int kPart = 30000;
constexpr int kPastPart = 3000;       // how far to look for the end of a paragraph
constexpr int kLongSection = 6000;    // characters: a "Cover" this long has real text in it as well

int length(const QStringList &sentences)
{
    int n = 0;
    for (const QString &s : sentences)
        n += int(s.size());
    return n;
}

QJsonObject readJson(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

bool writeJson(const QString &path, const QJsonObject &json)
{
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(json).toJson()) >= 0 && f.commit();
}
}

void MadeBook::Text::add(const QString &title, const QStringList &sentences)
{
    if (length(sentences) == 0)
        return;
    titles.append(title);
    chapters.append(sentences);
}

// shortcut: goes by titles only. Read4U (booktext.py) also knows such pages by their text; this is for
// EPUBs and text files it doesn't extract, and for an older Read4U.
void MadeBook::Text::dropFrontMatter()
{
    static const QRegularExpression front(QRegularExpression::anchoredPattern(
        R"re((?:front |book )?cover(?: page)?|half[ -]?title(?: page)?|title(?:[ -]?page)?|copyright(?: page| notice)?|colophon|imprint|also by\b.*|(?:table of |brief |detailed )?contents|toc|index|umschlag|cover(?:bild|seite)|titel(?:seite|blatt)?|impressum|inhalt|inhaltsverzeichnis|inhaltsübersicht|stichwortverzeichnis|register)re"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression address(QRegularExpression::anchoredPattern(
        R"re((?:https?://\S+|(?:www\.)?(?:[a-z0-9-]+\.)+[a-z]{2,12}(?:/\S*)?)\.?)re"), QRegularExpression::CaseInsensitiveOption);
    Text kept{lang, engine, {}, {}};
    for (int i = 0; i < chapters.size(); ++i)
        if (!front.match(titles[i].simplified()).hasMatch() || length(chapters[i]) >= kLongSection)
            kept.add(titles[i], chapters[i]);
    if (!kept.chapters.isEmpty())
        *this = kept;
    QMap<QString, int> ends;
    for (const QStringList &c : std::as_const(chapters))
        ++ends[c.last().trimmed().toLower()];
    for (QStringList &c : chapters)
        if (const QString last = c.last().trimmed(); c.size() > 1 && ends.value(last.toLower()) > 1 && address.match(last).hasMatch())
            c.removeLast();
}

void MadeBook::Text::splitLong()
{
    Text out{lang, engine, {}, {}};
    for (int i = 0; i < chapters.size(); ++i) {
        const int all = length(chapters[i]);
        if (all <= kTooLong) {
            out.add(titles[i], chapters[i]);
            continue;
        }
        const int parts = (all + kPart - 1) / kPart;
        const auto name = [&](int part) { return titles[i].isEmpty() ? QString() : QCoreApplication::translate("MadeBook", "%1, part %2").arg(titles[i]).arg(part); };
        QStringList now;
        int part = 1;
        qint64 at = 0;
        for (const QString &s : std::as_const(chapters[i])) {
            const qint64 end = qint64(all) * part / parts;
            if (part < parts && at >= end && (now.last().trimmed().isEmpty() || at >= end + kPastPart)) {
                out.add(name(part++), now);
                now.clear();
            }
            now.append(s);
            at += s.size();
        }
        out.add(name(part), now);
    }
    *this = out;
}

QVariantMap MadeBook::meta() const { return readJson(m_dir + "/meta.json").toVariantMap(); }

bool MadeBook::patch(const QVariantMap &changes) const
{
    QVariantMap m = meta();
    if (m.isEmpty())
        return false;   // removed meanwhile
    m.insert(changes);
    return writeJson(m_dir + "/meta.json", QJsonObject::fromVariantMap(m));
}

MadeBook::Text MadeBook::text() const
{
    const QJsonObject o = readJson(m_dir + "/book.json");
    Text t;
    t.lang = o.value("lang").toString();
    t.engine = o.value("engine").toString();
    for (const QJsonValue &c : o.value("chapters").toArray())
        t.add(c.toObject().value("title").toString(), c.toObject().value("sentences").toVariant().toStringList());
    return t;
}

bool MadeBook::create(const QVariantMap &meta, const Text &text) const
{
    QJsonArray chapters;
    for (int i = 0; i < text.chapters.size(); ++i)
        chapters.append(QJsonObject{{"title", text.titles[i]}, {"sentences", QJsonArray::fromStringList(text.chapters[i])}});
    QVariantMap m{{"episodeId", ""}, {"mediaType", "book"}, {"duration", 0.0}, {"chapters", QVariantList()},
                  {"tracks", QVariantList()}, {"addedAt", QDateTime::currentMSecsSinceEpoch()},
                  {"chapterCount", int(text.chapters.size())}, {"nextChapter", 0}, {"share", 0.0},
                  {"firstPart", firstPart(text, meta.value("title").toString())},
                  {"nextChars", length(text.chapters.value(0))}};
    m.insert(meta);
    QDir(m_dir).removeRecursively();
    return QDir().mkpath(m_dir)
        && writeJson(m_dir + "/book.json", {{"lang", text.lang}, {"engine", text.engine}, {"chapters", chapters}})
        && writeJson(m_dir + "/meta.json", QJsonObject::fromVariantMap(m));
}

bool MadeBook::addChapter(int chapter, const QString &file, double seconds) const
{
    const QVariantMap m = meta();
    const Text t = text();
    if (m.isEmpty() || chapter >= t.chapters.size() || !missing(m).contains(chapter))
        return false;
    const int next = qMax(m.value("nextChapter").toInt(), chapter + 1);
    QVariantList tracks = m.value("tracks").toList(), chapters = m.value("chapters").toList(), skipped, wanted;
    for (int c : missing(m))
        if (c < next && c != chapter)
            skipped.append(c);
    for (int c : numbers(m.value("wanted")))
        if (c != chapter)
            wanted.append(c);
    if (!file.isEmpty()) {
        const double start = startOf(m, chapter);
        int at = 0;
        for (int i = 0; i < chapters.size(); ++i) {   // there is one track for each of these
            QVariantMap c = chapters[i].toMap(), track = tracks[i].toMap();
            if (c.value("id").toInt() < chapter) {
                at = i + 1;
                continue;
            }
            c.insert("start", c.value("start").toDouble() + seconds);
            c.insert("end", c.value("end").toDouble() + seconds);
            track.insert("startOffset", track.value("startOffset").toDouble() + seconds);
            chapters[i] = c;
            tracks[i] = track;
        }
        tracks.insert(at, QVariantMap{{"file", file}, {"startOffset", start}, {"duration", seconds}});
        chapters.insert(at, QVariantMap{{"id", chapter}, {"start", start}, {"end", start + seconds}, {"title", t.titles[chapter]}});
    }
    double made = 0, after = 0;
    for (int c = 0; c < t.chapters.size(); ++c)
        if (!skipped.contains(c))
            (c < next ? made : after) += length(t.chapters[c]);
    return patch({{"tracks", tracks}, {"chapters", chapters}, {"duration", m.value("duration").toDouble() + seconds},
                  {"nextChapter", next}, {"skipped", skipped}, {"wanted", wanted}, {"share", made / (made + after)},
                  {"nextChars", length(t.chapters.value(next))}});
}

void MadeBook::addMissingText() const
{
    const QVariantMap m = meta();
    const QVariantList tracks = m.value("tracks").toList(), chapters = m.value("chapters").toList();
    Text t;
    for (int i = 0; i < tracks.size() && i < chapters.size(); ++i) {
        const QString audio = m_dir + '/' + tracks[i].toMap().value("file").toString();
        if (QFile::exists(SpokenText::fileFor(audio)))
            continue;
        if (t.chapters.isEmpty())
            t = text();
        const int c = chapters[i].toMap().value("id").toInt();
        if (c < t.chapters.size())
            SpokenText::save(audio, SpokenText::estimate(t.chapters[c], tracks[i].toMap().value("duration").toDouble(),
                                                        t.engine == "read4u" ? t.titles[c] : QString()), true);
    }
}

bool MadeBook::saveCover(const QByteArray &image) const { return saveCover(QImage::fromData(image)); }

bool MadeBook::saveCover(const QImage &image) const
{
    if (image.isNull())
        return false;
    // Audiobookshelf and lock screens show covers at about this size at most.
    const QImage fit = image.width() > 1400 || image.height() > 1400
        ? image.scaled(1400, 1400, Qt::KeepAspectRatio, Qt::SmoothTransformation) : image;
    QSaveFile f(coverPath());
    return f.open(QIODevice::WriteOnly) && fit.convertToFormat(QImage::Format_RGB32).save(&f, "JPG", 90) && f.commit();
}

int MadeBook::firstPart(const Text &text, const QString &bookTitle)
{
    // Titles of what comes before chapter one, in the languages TextBook knows headings for. "Start" is what
    // TextBook and Read4U call the pages before the first heading.
    static const QRegularExpression front(
        R"re(^(start|cover|half ?title|title ?page|frontispiece|front ?matter|copyright|colophon|imprint|contents|table of contents|dedication|epigraph|praise|also by|about|foreword|preface|introduction|prologue|acknowledge?ments?|author.?s note|note|translator.?s note|list of|umschlag|titelseite|titel|impressum|inhalt|inhaltsverzeichnis|widmung|motto|danksagung|vorwort|vorbemerkung|geleitwort|einleitung|einführung|prolog)\b)re",
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    const QString start = QCoreApplication::translate("TextBook", "Start");
    for (int i = 0; i < text.chapters.size(); ++i) {
        const QString title = text.titles[i].trimmed();
        const bool before = front.match(title).hasMatch() || title == start || title.isEmpty()
            || title.compare(bookTitle, Qt::CaseInsensitive) == 0 || length(text.chapters[i]) < kShortSection;
        if (!before)
            return i + 1;
    }
    return qMin(2, int(text.chapters.size()));   // only short sections: a small text
}

QList<int> MadeBook::numbers(const QVariant &list)
{
    QList<int> out;
    for (const QVariant &v : list.toList())
        out.append(v.toInt());
    return out;
}

QList<int> MadeBook::missing(const QVariantMap &meta)
{
    QList<int> out = numbers(meta.value("skipped"));
    for (int c = meta.value("nextChapter").toInt(); c < meta.value("chapterCount").toInt(); ++c)
        out.append(c);
    return out;
}

double MadeBook::startOf(const QVariantMap &meta, int chapter)
{
    double end = 0;
    for (const QVariant &v : meta.value("chapters").toList())
        if (v.toMap().value("id").toInt() < chapter)
            end = v.toMap().value("end").toDouble();
    return end;
}

int MadeBook::nextAfter(const QVariantMap &meta, double place, double *left)
{
    const int at = chapterAt(meta, place);
    for (int c : missing(meta))
        if (c > at) {
            *left = startOf(meta, c) - place;
            return c;
        }
    return -1;
}

double MadeBook::wholeDuration(const QVariantMap &meta)
{
    const double made = meta.value("duration").toDouble(), share = meta.value("share").toDouble();
    return partial(meta) && share > 0 ? made / share : made;
}

int MadeBook::chapterAt(const QVariantMap &meta, double seconds)
{
    int at = 0;
    for (const QVariant &v : meta.value("chapters").toList())
        if (seconds >= v.toMap().value("start").toDouble())
            at = v.toMap().value("id").toInt();
    return at;
}

QString MadeBook::safeName(const QString &name)
{
    static const QRegularExpression bad(R"re([/\\?%*:|"<>\x00-\x1f\x7f-\x9f]+)re"), ends(R"re(^[. ]+|[. ]+$)re");
    // Shortened by characters, well below the 255 bytes file systems and Audiobookshelf allow.
    return name.normalized(QString::NormalizationForm_C).replace(bad, " ").simplified().left(80).remove(ends);
}

QString MadeBook::fileName(int chapter, const QString &title)
{
    return QString("%1 %2").arg(chapter + 1, 3, 10, QChar('0')).arg(safeName(title)).trimmed() + ".m4a";
}
