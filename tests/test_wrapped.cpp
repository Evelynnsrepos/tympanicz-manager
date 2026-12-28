// Tests for the yearly wrapped: the log of played songs, the numbers made of a year, and collecting them from
// a fake Audiobookshelf and music server.
#include <QJsonArray>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "account/LocalDocs.h"
#include "sources/NavidromeSource.h"
#include "wrapped/Wrapped.h"
#include "wrapped/YearStats.h"

class WrappedTest : public QObject
{
    Q_OBJECT

    static QVariantMap song(const QString &id, const QString &title = "One", const QString &author = "Muse")
    {
        return {{"itemId", id}, {"title", title}, {"author", author}, {"duration", 100}};
    }
    static QJsonObject session(const QString &title, const QDateTime &at, double seconds, const QString &type = "book")
    {
        const bool book = type == "book";
        return {{"libraryItemId", "li_" + title}, {"mediaType", type}, {"date", at.date().toString(Qt::ISODate)}, {"timeListening", seconds},
                {"displayTitle", "episode"}, {"displayAuthor", "Ann"}, {"startedAt", at.toMSecsSinceEpoch()}, {"updatedAt", at.toMSecsSinceEpoch()},
                {"mediaMetadata", book ? QJsonObject{{"title", title}, {"authors", QJsonArray{QJsonObject{{"name", "Ann"}}}}, {"narrators", QJsonArray{"Nina"}}}
                                       : QJsonObject{{"title", title}, {"author", "Host"}}}};
    }
    static QDateTime at(int y, int m, int d, int h = 12) { return QDateTime(QDate(y, m, d), QTime(h, 0)); }
    static QString titleOf(const QVariantMap &s, const char *list) { return s.value(list).toList().value(0).toMap().value("title").toString(); }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("wrapped");
    }
    void init()
    {
        QSettings().clear();
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
    }

    void logCountsEachPlayOnce()
    {
        PlayLog log;
        log.add(song("nd:1"), 60, false, at(2026, 5, 1));
        log.add(song("nd:1"), 38, true, at(2026, 5, 1));
        log.add(song("nd:1"), 2, true, at(2026, 5, 1));   // the end is told more than once
        log.add(song("nd:1"), 50, false, at(2026, 5, 1));   // again, on repeat
        log.add(song("nd:1"), 50, true, at(2026, 5, 1));
        log.add(song("yt:2", "Two"), 100, true, at(2026, 6, 1));   // another month, another file
        log.flush();
        const QVariantMap s = YearStats::of({2026, {}, {}, PlayLog::read(2026), {}});
        QCOMPARE(s.value("plays").toInt(), 3);
        QCOMPARE(titleOf(s, "songs"), "One");
        QCOMPARE(s.value("musicSeconds").toDouble(), 300.0);
        QCOMPARE(s.value("days").toInt(), 2);
        QCOMPARE(s.value("undated").toDouble(), 0.0);
        QCOMPARE(PlayLog::years(), QList<int>{2026});
        QVERIFY(PlayLog::read(2025).isEmpty());
        QCOMPARE(LocalDocs::files("plays").size(), 2);
        QVERIFY(LocalDocs::syncable("plays/" + LocalDocs::files("plays").first()));
    }

    void logGoesOnAfterARestart()
    {
        { PlayLog log; log.add(song("nd:1"), 100, true, at(2026, 5, 1)); log.add(song("nd:1"), 10, false, at(2026, 5, 1)); }
        { PlayLog log; log.add(song("nd:1"), 90, true, at(2026, 5, 2)); }
        const QVariantMap s = YearStats::of({2026, {}, {}, PlayLog::read(2026), {}});
        QCOMPARE(s.value("plays").toInt(), 2);
        QCOMPARE(s.value("musicSeconds").toDouble(), 200.0);
    }

    void serverPlaysAreNotCountedTwice()
    {
        PlayLog log;
        log.add(song("nd:1"), 100, true, at(2026, 5, 1));
        log.add(song("nd:2", "Two"), 100, true, at(2026, 5, 1));
        log.flush();
        // Song 1 was also played elsewhere; the plays of song 2 are still on their way to the server.
        QVariantMap one = song("nd:1");
        one.insert("plays", 4);
        PlayLog::saveServerPlays("me", 2026, {one});
        const QVariantMap s = YearStats::of({2026, {}, {}, PlayLog::read(2026), PlayLog::readServerPlays(2026)});
        QCOMPARE(s.value("plays").toInt(), 5);
        QCOMPARE(s.value("musicSeconds").toDouble(), 500.0);
        QCOMPARE(s.value("undated").toDouble(), 300.0);
        QCOMPARE(s.value("artists").toList().size(), 1);
    }

    void numbersOfAYear()
    {
        QJsonArray sessions{session("Old", at(2025, 12, 31), 9999), session("Red", at(2026, 1, 1, 23), 7200), session("Red", at(2026, 1, 2, 23), 100),
                            session("Blue", at(2026, 1, 3, 23), 300), session("Pod", at(2026, 7, 1, 8), 600, "podcast")};
        const auto done = [](int y, const QJsonValue &episode, bool finished) {
            return QJsonObject{{"isFinished", finished}, {"episodeId", episode}, {"finishedAt", at(y, 3, 1).toMSecsSinceEpoch()}};
        };
        const QVariantMap s = YearStats::of({2026, sessions, {done(2026, QJsonValue(), true), done(2025, QJsonValue(), true),
                                                              done(2026, "ep", true), done(2026, QJsonValue(), false)}, {}, {}});
        QCOMPARE(s.value("seconds").toDouble(), 8200.0);
        QCOMPARE(s.value("podcastSeconds").toDouble(), 600.0);
        QCOMPARE(titleOf(s, "books"), "Red");
        QCOMPARE(titleOf(s, "shows"), "Pod");
        QCOMPARE(titleOf(s, "authors"), "Ann");
        QCOMPARE(s.value("narrator").toString(), "Nina");
        QCOMPARE(s.value("finished").toInt(), 1);
        QCOMPARE(s.value("streak").toInt(), 3);
        QCOMPARE(s.value("busiest").toMap().value("date").toDate(), QDate(2026, 1, 1));
        QCOMPARE(s.value("months").toList().value(6).toDouble(), 600.0);
        QCOMPARE(s.value("hours").toList().value(0).toDouble(), 3600.0);   // two hours from 23:00 on
        QCOMPARE(s.value("mood").toString(), "night");
    }

    void nothingPlayed()
    {
        const QVariantMap s = YearStats::of({2026, {}, {}, {}, {}});
        QCOMPARE(s.value("seconds").toDouble(), 0.0);
        QCOMPARE(s.value("mood").toString(), QString());
    }

    void yearInJanuary()
    {
        QCOMPARE(Wrapped::yearFor(QDate(2027, 1, 31)), 2026);
        QCOMPARE(Wrapped::yearFor(QDate(2027, 2, 1)), 2027);
    }

    void collectsFromBothServers()
    {
        const int year = QDate::currentDate().year();
        FakeServer server;
        bool statsFail = false;
        server.answer = [&](const FakeServer::Request &r) -> FakeServer::Reply {
            const QUrlQuery q(QUrl(QString::fromUtf8(r.path)));
            QJsonObject body;
            if (r.path.contains("listening-sessions")) {
                // Three pages; the second ends in the year before, so the third is not needed.
                const int page = q.queryItemValue("page").toInt();
                body = {{"numPages", 3}, {"sessions", page == 0 ? QJsonArray{session("Red", at(year, 2, 2), 1000)} : page == 2 ? QJsonArray()
                                                                : QJsonArray{session("Red", at(year, 1, 1), 1000), session("Red", at(year - 1, 12, 1), 1000)}}};
            } else if (r.path.contains("listening-stats")) {
                if (statsFail)
                    return {500, "no"};
                body = {{"days", QJsonObject{{QString("%1-01-01").arg(year), 1}, {QString("%1-12-01").arg(year - 1), 1}}}};
            } else if (r.path.contains("search3")) {
                const auto row = [](const char *id, int plays, int y) {
                    return QJsonObject{{"id", id}, {"title", id}, {"artist", "Muse"}, {"duration", 100}, {"playCount", plays}, {"created", QString("%1-05-01T00:00:00Z").arg(y)}};
                };
                body = {{"subsonic-response", QJsonObject{{"status", "ok"}, {"searchResult3", QJsonObject{{"song",
                         QJsonArray{row("new", 3, year), row("old", 50, year - 1), row("never", 0, year)}}}}}}};
            } else if (r.path.contains("/rest/"))
                body = {{"subsonic-response", QJsonObject{{"status", "ok"}}}};
            else if (r.path.contains("/login"))
                body = {{"user", QJsonObject{{"username", "u"}, {"token", "t"}}}};
            return {200, QJsonDocument(body).toJson()};
        };
        AbsClient abs;
        abs.login(server.url(), "u", "p");
        QTRY_VERIFY(abs.loggedIn());
        NavidromeSource music;
        QSignalSpy in(&music, &NavidromeSource::accountChanged);
        music.signIn(server.url(), "u", "p");
        QTRY_VERIFY(!in.isEmpty());

        Wrapped w(&abs, &music);
        w.setCoverLookup([](const QString &id) { return "cover:" + id; });
        w.open(year);
        QVERIFY(w.loading());
        QTRY_VERIFY(!w.loading());
        QVERIFY(!w.incomplete());
        QCOMPARE(w.stats().value("bookSeconds").toDouble(), 2000.0);
        QCOMPARE(server.count("GET /api/me/listening-sessions"), 2);
        QCOMPARE(w.stats().value("plays").toInt(), 3);   // "old" may have been played in other years
        QCOMPARE(w.stats().value("songs").toList().first().toMap().value("cover").toString(), "cover:nd:new");
        QVERIFY(w.years().contains(year - 1));
        QCOMPARE(w.fresh() == year, false);

        // Opening another year at once: only the last one counts.
        statsFail = true;
        w.open(year);
        w.open(year - 1);
        QTRY_VERIFY(!w.loading());
        QTest::qWait(100);
        QCOMPARE(w.year(), year - 1);
        QCOMPARE(w.stats().value("bookSeconds").toDouble(), 1000.0);
        QVERIFY(w.incomplete());
    }

    void savesPictures()
    {
        AbsClient abs;
        NavidromeSource music;
        Wrapped w(&abs, &music);
        QTemporaryDir dir;
        QImage big(2160, 3840, QImage::Format_ARGB32);
        big.fill(Qt::red);
        big.setDevicePixelRatio(2);
        QVERIFY(w.saveInto(big, QUrl::fromLocalFile(dir.path()), "a.png"));
        QCOMPARE(QImage(dir.filePath("a.png")).size(), QSize(1080, 1920));
        QVERIFY(!w.saveInto(big, QUrl::fromLocalFile(dir.filePath("missing")), "a.png"));
    }
};

QTEST_MAIN(WrappedTest)
#include "test_wrapped.moc"
