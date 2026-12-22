// SongMatch implementation: title and artist comparison, and the rule that a live, cover or remix
// version only matches when that version was asked for.
#include "SongMatch.h"

#include <QRegularExpression>

namespace {
const auto kUnicode = QRegularExpression::UseUnicodePropertiesOption;

bool hasWords(const QString &text, const QString &words)
{
    return !words.isEmpty() && QString(' ' + text + ' ').contains(' ' + words + ' ');
}

QString simple(const QString &text)   // lower case, accents and punctuation gone
{
    static const QRegularExpression marks("\\p{M}+", kUnicode), other("[^\\p{L}\\p{N}]+", kUnicode);
    return text.normalized(QString::NormalizationForm_KD).toLower().remove(marks).replace('&', " and ")
        .remove(QChar('\'')).remove(QChar(0x2019)).replace(other, " ").trimmed();
}

QString artist(const QString &text)
{
    const QString s = simple(text);
    return s.startsWith("the ") ? s.mid(4) : s;
}

QStringList versions(const QString &title)
{
    static const QStringList kinds{"live", "cover", "remix", "karaoke", "instrumental", "acoustic", "demo",
                                   "sped up", "slowed", "nightcore", "8d"};
    QStringList out;
    for (const QString &k : kinds)
        if (hasWords(simple(title), k))
            out << k;
    return out;
}

// Seconds between the two lengths, or 0 when one is not known.
double lengthGap(const QVariantMap &a, const QVariantMap &b)
{
    const double x = a.value("duration").toDouble(), y = b.value("duration").toDouble();
    return x > 0 && y > 0 ? qAbs(x - y) : 0;
}
}

QString SongMatch::plain(const QString &text)
{
    static const QRegularExpression brackets("\\([^)]*\\)|\\[[^\\]]*\\]"), tail("\\s[-–—]\\s.*$"),
        feat("\\s(feat|ft)\\.?\\s.*$", QRegularExpression::CaseInsensitiveOption);
    const QString s = simple(QString(text).remove(brackets).remove(tail).remove(feat));
    return s.isEmpty() ? simple(text) : s;
}

QString SongMatch::query(const QVariantMap &want)
{
    return (simple(want.value("author").toString().section(',', 0, 0)) + ' ' + plain(want.value("title").toString())).trimmed();
}

QVariantMap SongMatch::fromLibrary(const QVariantMap &want, const QVariantList &found)
{
    const QString title = plain(want.value("title").toString()), by = artist(want.value("author").toString().section(',', 0, 0));
    if (title.isEmpty())
        return {};
    QVariantMap best;
    int bestScore = -1;
    for (const QVariant &v : found) {
        const QVariantMap c = v.toMap();
        const QString cBy = artist(c.value("author").toString());
        if (plain(c.value("title").toString()) != title || versions(c.value("title").toString()) != versions(want.value("title").toString())
            || !(by.isEmpty() || hasWords(cBy, by) || hasWords(by, cBy)) || lengthGap(want, c) > 20)
            continue;
        const int score = plain(c.value("album").toString()) == plain(want.value("album").toString());
        if (score > bestScore) {
            bestScore = score;
            best = c;
        }
    }
    return best;
}

QVariantMap SongMatch::fromYouTube(const QVariantMap &want, const QVariantList &found)
{
    const QString title = plain(want.value("title").toString()), by = artist(want.value("author").toString().section(',', 0, 0));
    if (title.isEmpty())
        return {};
    QVariantMap best;
    int bestScore = -1;
    for (const QVariant &v : found) {   // in the search's own order, so the first of equals wins
        const QVariantMap c = v.toMap();
        const QString full = simple(c.value("title").toString());
        const QString channel = artist(c.value("author").toString());
        const bool byChannel = channel == by || QString(channel).remove(' ') == QString(by).remove(' ') + "vevo";
        if (!hasWords(full, title) || !(by.isEmpty() || byChannel || hasWords(channel, by) || hasWords(full, by))
            || versions(c.value("title").toString()) != versions(want.value("title").toString())
            || lengthGap(want, c) > 20 || c.value("duration").toDouble() > 20 * 60)   // albums, one-hour loops
            continue;
        const int score = (byChannel ? 2 : 0) + (plain(c.value("title").toString()) == title ? 1 : 0);
        if (score > bestScore) {
            bestScore = score;
            best = c;
        }
    }
    return best;
}
