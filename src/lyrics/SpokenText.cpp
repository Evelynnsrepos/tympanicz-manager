// SpokenText implementation: r4u's timing lines, estimated times, and writing the .lrc file.
#include "SpokenText.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

QString SpokenText::fileFor(const QString &audio)
{
    const qsizetype ending = QFileInfo(audio).suffix().size();
    return audio.chopped(ending ? ending + 1 : 0) + ".lrc";
}

QList<SpokenText::Line> SpokenText::fromRead4U(const QByteArray &said)
{
    QList<Line> out;
    for (const QByteArray &row : said.split('\n')) {
        const QJsonObject o = QJsonDocument::fromJson(row).object();   // other programs' messages aren't JSON
        if (o.contains("at") && o.contains("text"))
            out.append({o.value("at").toDouble(), o.value("text").toString()});
    }
    return out;
}

QList<SpokenText::Line> SpokenText::estimate(const QStringList &sentences, double seconds, const QString &title)
{
    // Read4U's pauses: before and after the title, at the end, and about 0.4 s after a sentence. An empty one is a new paragraph.
    const bool narrator = !title.isEmpty();
    double lead = narrator ? 0.75 : 0, afterTitle = narrator ? 1.6 : 0, tail = narrator ? 2 : 0, pause = narrator ? 0.4 : 0;
    qsizetype chars = title.size();
    for (const QString &s : sentences)
        chars += s.size();
    if (chars == 0)
        return {};
    double talking = seconds - lead - afterTitle - tail - pause * sentences.size();
    if (talking < seconds / 3) {   // the pauses can't be like that
        talking = seconds;
        lead = afterTitle = tail = pause = 0;
    }
    const double perChar = talking / chars;
    double at = lead + title.size() * perChar + afterTitle;
    QList<Line> out;
    for (const QString &s : sentences) {
        if (!s.trimmed().isEmpty())
            out.append({at, s});
        at += s.size() * perChar + pause;
    }
    return out;
}

QHash<QString, QString> SpokenText::onServer(const QVariantMap &item)
{
    QHash<QString, QString> out;
    for (const QVariant &v : item.value("libraryFiles").toList()) {
        const QString name = v.toMap().value("metadata").toMap().value("relPath").toString();
        if (name.endsWith(".lrc"))
            out.insert(name, "/api/items/" + item.value("id").toString() + "/file/" + v.toMap().value("ino").toString());
    }
    return out;
}

bool SpokenText::save(const QString &audio, const QList<Line> &lines, bool estimated)
{
    if (lines.isEmpty())
        return false;
    QByteArray lrc = estimated ? QByteArray(kEstimated) + '\n' : QByteArray();
    for (const Line &l : lines) {
        const qint64 hundredths = qRound64(l.at * 100);
        lrc += QString("[%1:%2.%3] %4\n").arg(hundredths / 6000, 2, 10, QChar('0')).arg(hundredths / 100 % 60, 2, 10, QChar('0'))
                   .arg(hundredths % 100, 2, 10, QChar('0')).arg(l.text.simplified()).toUtf8();
    }
    QSaveFile f(fileFor(audio));
    return f.open(QIODevice::WriteOnly) && f.write(lrc) == lrc.size() && f.commit();
}
