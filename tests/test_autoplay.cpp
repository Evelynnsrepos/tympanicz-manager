// Tests for Autoplay and the discovery half of NavidromeSource: which songs follow when the queue ends,
// when none do, and what an artist page holds, against a fake Subsonic server.
#include <QJsonArray>
#include <QSettings>
#include <QTest>
#include <QUrlQuery>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "app/Autoplay.h"
#include "player/PlaybackQueue.h"
#include "sources/NavidromeSource.h"

class AutoplayTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;
    int m_similar = 12;   // songs of the same artist the server calls similar

    static QJsonObject song(const QString &id, const QString &artist, int plays = 0)
    {
        return {{"id", id}, {"title", "T" + id}, {"artist", artist}, {"artistId", "id-" + artist}, {"genre", "Rock"}, {"playCount", plays}};
    }
    static QVariantMap entry(const QString &id) { return {{"itemId", id}, {"title", id}}; }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("autoplay");
        m_server.answer = [this](const FakeServer::Request &r) -> FakeServer::Reply {
            const QUrlQuery q(QUrl(QString::fromUtf8(r.path)));
            QJsonObject body{{"status", "ok"}};
            QJsonArray songs;
            if (r.path.contains("getSong"))
                body.insert("song", song(q.queryItemValue("id"), "Muse"));
            else if (r.path.contains("getSimilarSongs")) {
                for (int i = 0; i < m_similar; ++i)
                    songs.append(song("m" + QString::number(i), "Muse"));
                body.insert("similarSongs", QJsonObject{{"song", songs}});
            } else if (r.path.contains("getRandomSongs")) {
                for (int i = 0; i < 30; ++i)
                    songs.append(song("r" + QString::number(i), "Someone"));
                body.insert("randomSongs", QJsonObject{{"song", songs}});
            } else if (r.path.contains("search3")) {
                body.insert("searchResult3", QJsonObject{
                    {"artist", QJsonArray{QJsonObject{{"id", "x"}, {"name", "Muse & Co"}}, QJsonObject{{"id", "id-Muse"}, {"name", "Muse"}}}},
                    {"song", QJsonArray{song("a", "Muse", 1), song("b", "Other"), song("c", "Muse", 5)}}});
            } else if (r.path.contains("getArtistInfo2")) {
                body.insert("artistInfo2", QJsonObject{{"biography", "A <a href='x'>band</a>"}, {"similarArtist", QJsonArray{QJsonObject{{"id", "s"}, {"name", "Placebo"}}}}});
            } else if (r.path.contains("getArtist")) {
                body.insert("artist", QJsonObject{{"id", "id-Muse"}, {"name", "Muse"}, {"album", QJsonArray{
                    QJsonObject{{"id", "1"}, {"name", "Old"}, {"year", 1999}}, QJsonObject{{"id", "2"}, {"name", "New"}, {"year", 2022}}}}});
            }
            return {200, QJsonDocument(QJsonObject{{"subsonic-response", body}}).toJson()};
        };
    }
    void init() { QSettings().clear(); m_similar = 12; }

    void goesOnWithSimilarSongs()
    {
        NavidromeSource nd;
        nd.signIn(m_server.url(), "eve", "pw");
        PlaybackQueue q("musicQueue");
        Autoplay autoplay(&q, &nd);
        q.setList({entry("nd:m0"), entry("nd:m1")}, 0);
        autoplay.keepGoing();   // not at the end yet
        QTest::qWait(100);
        QCOMPARE(q.entries().size(), 2);

        q.next(true);
        autoplay.keepGoing();
        autoplay.keepGoing();
        QTRY_COMPARE(q.entries().size(), 22);
        QStringList ids;
        int same = 0;
        for (const QVariant &v : q.entries().mid(2)) {
            ids << v.toMap().value("itemId").toString();
            same += v.toMap().value("author") == "Muse";
        }
        QCOMPARE(same, 5);   // not only that artist
        QVERIFY(!ids.contains("nd:m0") && !ids.contains("nd:m1"));
        QCOMPARE(ids.removeDuplicates(), 0);

        autoplay.setOn(false);
        QCOMPARE(q.entries().size(), 2);
        autoplay.keepGoing();
        QTest::qWait(100);
        QCOMPARE(q.entries().size(), 2);
    }
    void leavesOtherQueuesAlone()
    {
        NavidromeSource nd;
        nd.signIn(m_server.url(), "eve", "pw");
        PlaybackQueue q("musicQueue");
        Autoplay autoplay(&q, &nd);
        q.setList({entry("yt:1")}, 0);
        autoplay.keepGoing();
        q.setList({entry("nd:1")}, 0);
        q.setRepeat("all");
        autoplay.keepGoing();
        q.setRepeat("off");
        autoplay.keepGoing();
        q.setList({entry("nd:2")}, 0);   // something else was picked before the answer
        QTest::qWait(300);
        QCOMPARE(q.entries().size(), 1);
    }
    void artistPage()
    {
        NavidromeSource nd;
        nd.signIn(m_server.url(), "eve", "pw");
        nd.openArtist("muse");
        QVERIFY(nd.artist().value("loading").toBool());
        QTRY_VERIFY(nd.artist().contains("songs") && nd.artist().contains("similar") && nd.artist().contains("topSongs"));
        const QVariantMap a = nd.artist();
        QCOMPARE(a.value("name").toString(), QString("Muse"));
        QCOMPARE(a.value("albums").toList().first().toMap().value("title").toString(), QString("New"));
        QCOMPARE(a.value("songs").toList().size(), 2);
        QCOMPARE(a.value("songs").toList().first().toMap().value("itemId").toString(), QString("nd:c"));   // most played
        QCOMPARE(a.value("similar").toList().first().toMap().value("title").toString(), QString("Placebo"));
        QCOMPARE(a.value("about").toString(), QString("A band"));

        nd.openArtist("Nobody");
        QTRY_VERIFY(!nd.artist().value("loading").toBool());
        QVERIFY(nd.artist().value("id").toString().isEmpty());
        nd.openArtistOf("nd:42", "Muse, but written differently");   // the song knows better
        QTRY_COMPARE(nd.artist().value("name").toString(), QString("Muse"));
    }
};

QTEST_GUILESS_MAIN(AutoplayTest)
#include "test_autoplay.moc"
