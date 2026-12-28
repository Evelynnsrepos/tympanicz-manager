// PlayLog implementation: the month's file in memory, written once a minute and at the end of every song.
#include "PlayLog.h"

#include "core/Device.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

// shortcut: every month stays a file of its own, and syncing looks at all of them once a minute. Fine for some
// years of listening on a few devices; join the months of past years if that gets slow.
namespace {
QString folder() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/plays"; }

QJsonObject readFile(const QString &name)
{
    QFile f(folder() + '/' + name);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

void writeFile(const QString &name, const QJsonObject &o)
{
    QSaveFile f(folder() + '/' + name);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

QList<QJsonObject> readAll(const QString &pattern)
{
    QList<QJsonObject> out;
    for (const QString &name : QDir(folder()).entryList({pattern}, QDir::Files))
        out.append(readFile(name));
    return out;
}
}

PlayLog::~PlayLog()
{
    if (QDir(folder()).exists())   // not after "Delete all my data"
        flush();
}

void PlayLog::add(const QVariantMap &info, double seconds, bool ended, const QDateTime &now)
{
    const QString id = info.value("itemId").toString();
    const bool play = ended && m_ended != id;
    m_ended = ended ? id : QString();
    if (id.isEmpty() || (seconds <= 0 && !play))
        return;
    const QString file = Device::id() + now.toString("-yyyy-MM") + ".json";
    if (file != m_file) {
        flush();
        QDir().mkpath(folder());
        m_file = file;
        m_month = readFile(file);
    }
    QJsonObject songs = m_month["songs"].toObject(), song = songs[id].toObject(), days = m_month["days"].toObject();
    QJsonArray hours = m_month["hours"].toArray();
    while (hours.size() < 24)
        hours.append(0);
    song["title"] = info.value("title").toString();
    song["author"] = info.value("author").toString();
    song["duration"] = info.value("duration").toDouble();
    song["plays"] = song["plays"].toInt() + play;
    song["seconds"] = song["seconds"].toDouble() + seconds;
    songs[id] = song;
    const QString day = now.date().toString(Qt::ISODate);
    days[day] = days[day].toDouble() + seconds;
    const int hour = now.time().hour();
    hours[hour] = hours[hour].toDouble() + seconds;
    m_month = {{"songs", songs}, {"days", days}, {"hours", hours}};
    m_unsaved = true;
    if (play || !m_savedAt.isValid() || qAbs(m_savedAt.secsTo(now)) >= 60) {
        m_savedAt = now;
        flush();
    }
}

void PlayLog::flush()
{
    if (m_unsaved)
        writeFile(m_file, m_month);
    m_unsaved = false;
}

QList<QJsonObject> PlayLog::read(int year) { return readAll(QString("*-%1-??.json").arg(year)); }

QList<int> PlayLog::years()
{
    static const QRegularExpression name("-(\\d{4})(-\\d{2})?\\.json$");
    QList<int> out;
    for (const QString &f : QDir(folder()).entryList({"*.json"}, QDir::Files))
        if (const int year = name.match(f).captured(1).toInt(); year && !out.contains(year))
            out.append(year);
    return out;
}

void PlayLog::saveServerPlays(const QString &account, int year, const QVariantList &songs)
{
    QJsonObject all;
    for (const QVariant &v : songs) {
        QJsonObject s = QJsonObject::fromVariantMap(v.toMap());
        const QString id = s.take("itemId").toString();
        all.insert(id, s);
    }
    if (all.isEmpty())
        return;
    const QString who = QString::fromLatin1(QCryptographicHash::hash(account.toUtf8(), QCryptographicHash::Sha1).toHex().left(8));
    QDir().mkpath(folder());
    writeFile(QString("server-%1-%2.json").arg(who).arg(year), {{"songs", all}});
}

QList<QJsonObject> PlayLog::readServerPlays(int year) { return readAll(QString("server-*-%1.json").arg(year)); }
