// YearStats implementation: adds sessions and plays up by title, person, day and hour, then sorts.
#include "YearStats.h"

#include <QDateTime>
#include <QHash>
#include <QMap>
#include <algorithm>

namespace {
// Adds up time and plays per thing. The same title by the same person is one thing, whichever server it came from.
class Tally
{
public:
    void add(const QString &itemId, const QString &title, const QString &author, double seconds, int plays = 0)
    {
        if (title.isEmpty())
            return;
        Row &r = m_rows[title.toLower() + '\n' + author.toLower()];
        if (r.title.isEmpty())
            r = {itemId, title, author, 0, 0};
        r.seconds += seconds;
        r.plays += plays;
    }
    int count() const { return int(m_rows.size()); }
    QVariantList top(int n, bool byPlays = false) const
    {
        QList<Row> rows = m_rows.values();
        std::sort(rows.begin(), rows.end(), [=](const Row &a, const Row &b) {
            if (byPlays && a.plays != b.plays)
                return a.plays > b.plays;
            return a.seconds != b.seconds ? a.seconds > b.seconds : a.title < b.title;
        });
        QVariantList out;
        for (const Row &r : rows.mid(0, n))
            out.append(QVariantMap{{"itemId", r.itemId}, {"title", r.title}, {"author", r.author}, {"seconds", r.seconds}, {"plays", r.plays}});
        return out;
    }

private:
    struct Row { QString itemId, title, author; double seconds = 0; int plays = 0; };
    QHash<QString, Row> m_rows;
};

int longestStreak(const QMap<QDate, double> &days)
{
    int best = 0, run = 0;
    QDate last;
    for (auto it = days.begin(); it != days.end(); ++it) {
        run = last.isValid() && last.addDays(1) == it.key() ? run + 1 : 1;
        last = it.key();
        best = qMax(best, run);
    }
    return best;
}

QString moodOf(const QList<double> &hours)
{
    const auto sum = [&](int from, int count) {
        double s = 0;
        for (int i = 0; i < count; ++i)
            s += hours[(from + i) % 24];
        return s;
    };
    // Six hours each, so none wins by being longer.
    const QList<QPair<double, QString>> parts{{sum(5, 6), "early"}, {sum(11, 6), "day"}, {sum(17, 6), "evening"}, {sum(23, 6), "night"}};
    const auto most = std::max_element(parts.begin(), parts.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    return most->first > 0 ? most->second : QString();
}
}

QVariantMap YearStats::of(const Input &in)
{
    Tally books, shows, authors, narrators, songs, artists;
    QMap<QDate, double> days;
    QList<double> months(12), hours(24);
    double bookSeconds = 0, podcastSeconds = 0, musicSeconds = 0, dated = 0;
    const auto onDay = [&](const QString &text, double seconds) {
        const QDate d = QDate::fromString(text, Qt::ISODate);
        if (d.year() != in.year || seconds <= 0)
            return;
        days[d] += seconds;
        months[d.month() - 1] += seconds;
    };

    for (const QJsonValue &v : in.sessions) {
        const QJsonObject s = v.toObject(), meta = s["mediaMetadata"].toObject();
        const QString date = s["date"].toString();
        const double seconds = s["timeListening"].toDouble();
        if (date.left(4).toInt() != in.year || seconds <= 0)
            continue;
        const QString title = meta["title"].toString(s["displayTitle"].toString()), itemId = s["libraryItemId"].toString();
        if (s["mediaType"] == "podcast") {
            podcastSeconds += seconds;
            shows.add(itemId, title, meta["author"].toString(), seconds);
        } else {
            bookSeconds += seconds;
            books.add(itemId, title, s["displayAuthor"].toString(), seconds);
            for (const QJsonValue &a : meta["authors"].toArray())
                authors.add({}, a["name"].toString(), {}, seconds);
            for (const QJsonValue &n : meta["narrators"].toArray())
                narrators.add({}, n.toString(), {}, seconds);
        }
        onDay(date, seconds);
        // Spread over the hours from its start on.
        const int first = QDateTime::fromMSecsSinceEpoch(s["startedAt"].toInteger()).time().hour();
        double left = seconds;
        for (int h = first; left > 0 && h < first + 24; ++h, left -= 3600)
            hours[h % 24] += qMin(left, 3600.0);
    }

    // Songs: what this and the other devices saw, added up. The music server also knows plays from before that and from
    // other apps, but not those without a connection, so the higher count is the right one.
    struct Song { QString title, author; double duration = 0, seconds = 0; int plays = 0, onServer = 0; };
    QHash<QString, Song> heard;
    const auto collect = [&](const QJsonObject &file, bool server) {
        const QJsonObject all = file["songs"].toObject();
        for (auto it = all.begin(); it != all.end(); ++it) {
            const QJsonObject o = it.value().toObject();
            Song &s = heard[it.key()];
            s.title = o["title"].toString();
            s.author = o["author"].toString();
            s.duration = o["duration"].toDouble();
            s.seconds += o["seconds"].toDouble();
            (server ? s.onServer : s.plays) += o["plays"].toInt();
        }
    };
    for (const QJsonObject &file : in.serverPlays)
        collect(file, true);
    for (const QJsonObject &file : in.plays) {
        collect(file, false);
        const QJsonObject perDay = file["days"].toObject();
        for (auto it = perDay.begin(); it != perDay.end(); ++it)
            onDay(it.key(), it.value().toDouble());
        const QJsonArray perHour = file["hours"].toArray();
        for (int h = 0; h < qMin(24, int(perHour.size())); ++h)
            hours[h] += perHour[h].toDouble();
    }
    int plays = 0;
    for (auto it = heard.cbegin(); it != heard.cend(); ++it) {
        const Song &s = it.value();
        if (it.key().startsWith("tts_")) {   // an audiobook made on that device
            bookSeconds += s.seconds;
            books.add(it.key(), s.title, s.author, s.seconds);
            continue;
        }
        const int count = qMax(s.plays, s.onServer);
        const double seconds = s.seconds + (count - s.plays) * s.duration;
        dated += s.seconds;
        plays += count;
        musicSeconds += seconds;
        if (count > 0)
            songs.add(it.key(), s.title, s.author, seconds, count);
        artists.add(it.key(), s.author, {}, seconds, count);
    }

    int finished = 0;
    for (const QJsonValue &v : in.progress)
        if (v["isFinished"].toBool() && v["episodeId"].toString().isEmpty()
            && QDateTime::fromMSecsSinceEpoch(v["finishedAt"].toInteger()).date().year() == in.year)
            ++finished;

    QVariantMap busiest;   // date as a local time: QML reads a bare date as UTC, which is the day before in America
    for (auto it = days.cbegin(); it != days.cend(); ++it)
        if (it.value() > busiest.value("seconds").toDouble())
            busiest = {{"date", it.key().startOfDay()}, {"seconds", it.value()}};
    const QVariantList narrator = narrators.top(1);
    const auto list = [](const QList<double> &values) { return QVariantList(values.begin(), values.end()); };
    return {{"seconds", bookSeconds + podcastSeconds + musicSeconds}, {"bookSeconds", bookSeconds}, {"podcastSeconds", podcastSeconds},
            {"musicSeconds", musicSeconds}, {"books", books.top(5)}, {"shows", shows.top(5)}, {"songs", songs.top(50, true)},
            {"artists", artists.top(5, true)}, {"authors", authors.top(5)},
            {"narrator", narrator.isEmpty() ? QString() : narrator.first().toMap().value("title").toString()},
            {"bookCount", books.count()}, {"finished", finished}, {"songCount", songs.count()}, {"plays", plays},
            {"days", int(days.size())}, {"busiest", busiest}, {"streak", longestStreak(days)},
            {"months", list(months)}, {"hours", list(hours)}, {"mood", moodOf(hours)}, {"undated", musicSeconds - dated}};
}
