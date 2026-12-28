// ChapterPart implementation: finding the sentence to go on with, and the file.
#include "ChapterPart.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QFile>
#include <QHash>
#include <QSaveFile>

namespace {
// What survives Read4U's cleaning up of marks and spaces.
QString plain(const QString &s)
{
    QString out;
    for (const QChar c : s)
        if (c.isLetterOrNumber())
            out += c.toLower();
    return out;
}
QByteArray fingerprint(const QStringList &text) { return QCryptographicHash::hash(text.join('\n').toUtf8(), QCryptographicHash::Sha1); }
}

std::pair<int, int> ChapterPart::reached(const QStringList &sentences, const QList<SpokenText::Line> &lines, double seconds)
{
    QString all;
    QHash<qsizetype, int> starts;   // place in `all` -> sentence
    for (int i = 0; i < sentences.size(); ++i) {
        const QString p = plain(sentences[i]);
        if (!p.isEmpty())
            starts.insert(all.size(), i);
        all += p;
    }
    std::pair<int, int> best{0, 0};
    qsizetype at = 0;
    for (int i = 0; i < lines.size() && lines[i].at <= seconds; ++i) {
        const QString p = plain(lines[i].text);
        const qsizetype found = p.isEmpty() ? -1 : all.indexOf(p, at);
        // Not there: the title, or words that were written out ("Dr."). After such a gap a short one ("No.") says nothing.
        if (found < 0 || found - at > 2000 || (found > at && p.size() < 12))
            continue;
        if (const int s = starts.value(found, 0); s > 0)
            best = {s, i};
        at = found + p.size();
    }
    return best;
}

bool ChapterPart::save(const QString &file, const QStringList &text) const
{
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    QDataStream s(&f);
    s << fingerprint(text) << qint32(next) << qint32(rate) << qint32(lines.size());
    for (const SpokenText::Line &l : lines)
        s << l.at << l.text;
    s << pcm;
    return s.status() == QDataStream::Ok && f.commit();
}

ChapterPart ChapterPart::load(const QString &file, const QStringList &text)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QDataStream s(&f);
    QByteArray of;
    ChapterPart p;
    qint32 next = 0, rate = 0, count = 0;
    s >> of >> next >> rate >> count;
    if (of != fingerprint(text))
        return {};
    for (qint32 i = 0; i < count && s.status() == QDataStream::Ok; ++i) {
        SpokenText::Line l;
        s >> l.at >> l.text;
        p.lines.append(l);
    }
    s >> p.pcm;
    p.next = next;
    p.rate = rate;
    return s.status() == QDataStream::Ok && rate > 0 ? p : ChapterPart();
}
