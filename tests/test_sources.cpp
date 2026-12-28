// Unit tests for music sources: YouTube audio stream choice, Navidrome (Subsonic) token auth.
#include <QJsonArray>
#include <QSettings>
#include <QSignalSpy>
#include <QTest>
#include <QUrlQuery>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "sources/FetchClient.h"
#include "sources/NavidromeSource.h"
#include "sources/YouTubeSource.h"

class SourcesTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("sources");
        QSettings().clear();
    }
    void loginsMoveOutOfTheSettingsFile()
    {
        QSettings s;
        s.setValue("navidrome/url", "http://nas:4533");
        s.setValue("navidrome/user", "eve");
        s.setValue("navidrome/salt", "abc");
        s.setValue("navidrome/token", "secret1");
        s.setValue("fetch/url", "http://nas:8788");
        s.setValue("fetch/token", "secret2");
        for (int start = 0; start < 2; ++start) {
            NavidromeSource nd;
            FetchClient fetch;
            QVERIFY(nd.signedIn() && fetch.configured());
            QCOMPARE(QUrlQuery(QUrl(nd.coverFor("nd:1"))).queryItemValue("t"), QString("secret1"));
            QCOMPARE(QUrlQuery(QUrl(nd.coverFor("nd:1"))).queryItemValue("s"), QString("abc"));
            for (const QString &k : QSettings().allKeys())
                QVERIFY2(!QSettings().value(k).toString().contains("secret"), qPrintable(k));
        }
        NavidromeSource().signOut();
        FetchClient().configure({}, {});
        QVERIFY(fakeSecrets().isEmpty());
        QVERIFY(!NavidromeSource().signedIn() && !FetchClient().configured());
    }
    void bigMusicLibraryAndAFailedSecondLogin()
    {
        FakeServer server;
        bool good = true;
        server.answer = [&](const FakeServer::Request &r) -> FakeServer::Reply {
            const QUrlQuery q(QUrl(QString::fromUtf8(r.path)));
            QJsonObject body{{"status", good ? "ok" : "failed"}, {"error", QJsonObject{{"message", "Wrong password"}}}};
            if (r.path.contains("getAlbumList2")) {
                QJsonArray albums;
                const int from = q.queryItemValue("offset").toInt();
                for (int i = from; i < qMin(1203, from + 500); ++i)
                    albums.append(QJsonObject{{"id", QString::number(i)}, {"name", "A"}});
                body.insert("albumList2", QJsonObject{{"album", albums}});
            }
            return {200, QJsonDocument(QJsonObject{{"subsonic-response", body}}).toJson()};
        };
        NavidromeSource nd;
        nd.signIn(server.url(), "eve", "pw");
        QTRY_COMPARE(nd.albums().size(), 1203);
        const QString cover = nd.coverFor("nd:1");
        good = false;
        nd.signIn(server.url(), "bob", "wrong");
        QTRY_VERIFY(nd.error().contains("Wrong password"));
        QVERIFY(nd.signedIn());
        QCOMPARE(nd.username(), QString("eve"));
        QCOMPARE(nd.coverFor("nd:1"), cover);
    }
    void theListOpenedLastIsShown()
    {
        FakeServer server;
        server.answer = [&](const FakeServer::Request &r) -> FakeServer::Reply {
            QJsonObject body{{"status", "ok"}};
            const QString id = QUrlQuery(QUrl(QString::fromUtf8(r.path))).queryItemValue("id");
            if (r.path.contains("getAlbum?"))
                body.insert("album", QJsonObject{{"song", QJsonArray{QJsonObject{{"id", "song-" + id}, {"title", "T"}}}}});
            return {200, QJsonDocument(QJsonObject{{"subsonic-response", body}}).toJson()};
        };
        NavidromeSource nd;
        nd.signIn(server.url(), "eve", "pw");
        nd.openAlbum("a", "A");
        QCOMPARE(nd.songsTitle(), QString("A"));   // at once, before the answer
        QTRY_COMPARE(nd.songs().size(), 1);
        nd.openAlbum("b", "B");
        QVERIFY(nd.songs().isEmpty());   // not the songs of the one before
        nd.openAlbum("c", "C");
        QTRY_COMPARE(nd.songs().size(), 1);
        QTest::qWait(100);
        QCOMPARE(nd.songs().first().toMap().value("itemId").toString(), QString("nd:song-c"));
        nd.search("fog");
        QCOMPARE(nd.songsId(), QString("fog"));
        QVERIFY(nd.songsKind().isEmpty());
        nd.signOut();
    }
    void prefersMp4Audio()
    {
        const QVariantList f{
            QVariantMap{{"type", "video/mp4"}, {"bitrate", 900000}, {"url", "v"}},
            QVariantMap{{"type", "audio/webm; codecs=opus"}, {"bitrate", 160000}, {"url", "opus"}},
            QVariantMap{{"type", "audio/mp4; codecs=mp4a"}, {"bitrate", 128000}, {"url", "aac"}},
            QVariantMap{{"type", "audio/mp4; codecs=mp4a"}, {"bitrate", 48000}, {"url", "aac-low"}}};
        QCOMPARE(YouTubeSource::bestAudioUrl(f), QString("aac"));
        YouTubeSource yt;
        yt.setInstance("192.168.178.20:3000/");
        QCOMPARE(yt.instance(), QString("http://192.168.178.20:3000"));
        yt.setInstance("inv.example.org");
        QCOMPARE(yt.instance(), QString("https://inv.example.org"));
        QVERIFY(YouTubeSource::owns("yt:abc"));
        QVERIFY(!YouTubeSource::owns("li_123"));
    }

    void subsonicToken()
    {
        // Example from the Subsonic API documentation.
        QCOMPARE(NavidromeSource::tokenFor("sesame", "c19b2d"), QString("26719a1196d2a940705a59634eb18eab"));
        QVERIFY(NavidromeSource::owns("nd:42"));
        QVERIFY(!NavidromeSource::owns("yt:42"));
    }
};

QTEST_GUILESS_MAIN(SourcesTest)
#include "test_sources.moc"
