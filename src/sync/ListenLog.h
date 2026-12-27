// ListenLog: listening time the server doesn't know about yet, as playback sessions for Audiobookshelf's
// /api/session/local-all: what was heard from downloads, or while the server was away. The server takes
// each session by its id, so sending one again (with more time in it) never counts twice.
#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QLocale>
#include <QUuid>
#include <QVariantMap>

class ListenLog
{
public:
    explicit ListenLog(const QJsonArray &saved = {}) : m_all(saved) {}
    QJsonArray toJson() const { return m_all; }

    void add(const QVariantMap &info, double currentTime, double seconds, const QDateTime &now = QDateTime::currentDateTime())
    {
        const QString itemId = info.value("itemId").toString(), episodeId = info.value("episodeId").toString();
        const QString date = now.date().toString(Qt::ISODate);
        const qint64 at = now.toMSecsSinceEpoch();
        for (qsizetype i = m_all.size() - 1; i >= 0; --i) {   // the same sitting goes on
            QJsonObject s = m_all[i].toObject();
            if (s["libraryItemId"] != itemId || s["episodeId"].toString() != episodeId || s["date"] != date
                || at - s["updatedAt"].toInteger() > kSitting)
                continue;
            s["timeListening"] = s["timeListening"].toDouble() + seconds;
            s["currentTime"] = currentTime;
            s["updatedAt"] = at;
            m_all[i] = s;
            return;
        }
        QJsonObject s{{"id", QUuid::createUuid().toString(QUuid::WithoutBraces)}, {"libraryItemId", itemId},
                      {"mediaType", episodeId.isEmpty() ? "book" : "podcast"}, {"displayTitle", info.value("title").toString()},
                      {"displayAuthor", info.value("author").toString()}, {"duration", info.value("duration").toDouble()},
                      {"playMethod", 3}, {"mediaPlayer", "qt"}, {"date", date}, {"dayOfWeek", QLocale::c().dayName(now.date().dayOfWeek())},
                      {"startTime", qMax(0.0, currentTime - seconds)}, {"currentTime", currentTime}, {"timeListening", seconds},
                      {"startedAt", at - qint64(seconds * 1000)}, {"updatedAt", at}};
        if (!episodeId.isEmpty())
            s["episodeId"] = episodeId;
        m_all.append(s);
    }

    // What has changed since it was last sent.
    QJsonArray unsent() const
    {
        QJsonArray out;
        for (const QJsonValue &v : m_all) {
            QJsonObject s = v.toObject();
            if (s.take("sentAt").toInteger() < s["updatedAt"].toInteger())
                out.append(s);
        }
        return out;
    }

    // The server has these. Finished sittings are forgotten here, the last ones may go on.
    void sent(const QJsonArray &sessions, qint64 now = QDateTime::currentMSecsSinceEpoch())
    {
        QHash<QString, qint64> at;
        for (const QJsonValue &v : sessions)
            at.insert(v["id"].toString(), v["updatedAt"].toInteger());
        QJsonArray left;
        for (const QJsonValue &v : std::as_const(m_all)) {
            QJsonObject s = v.toObject();
            if (at.contains(s["id"].toString()))
                s["sentAt"] = at.value(s["id"].toString());
            if (s["sentAt"].toInteger() < s["updatedAt"].toInteger() || now - s["updatedAt"].toInteger() < kSitting)
                left.append(s);
        }
        m_all = left;
    }

private:
    static constexpr qint64 kSitting = 10 * 60 * 1000;
    QJsonArray m_all;
};
