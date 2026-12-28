// Tests for Podcasts against a fake Audiobookshelf: subscribing, new episodes and which of them go to this
// device, marking as played (also offline), older episodes from the feed, and another account signing in.
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QTimer>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "downloads/DownloadManager.h"
#include "media/MediaStore.h"
#include "podcasts/Podcasts.h"
#include "sync/ProgressSync.h"

class PodcastsTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;
    QHash<QByteArray, QByteArray> m_sent;           // "VERB path" -> last body
    QHash<QByteArray, FakeServer::Reply> m_files;   // extra answers by path
    QByteArray m_userType;

    static QByteArray json(QByteArray text) { return text.replace('\'', '"'); }
    static QByteArray episode(const QByteArray &id, qint64 addedAt, qint64 published)
    {
        return "{'libraryItemId':'show','id':'" + id + "','title':'T " + id + "','duration':100,'addedAt':" + QByteArray::number(addedAt)
               + ",'publishedAt':" + QByteArray::number(published) + ",'podcast':{'metadata':{'title':'Show'}}}";
    }
    void recent(const QList<QByteArray> &episodes) { m_files["/api/libraries/pods/recent-episodes"] = {200, json("{'episodes':[" + episodes.join(',') + "]}")}; }
    FakeServer::Reply answer(const FakeServer::Request &r)
    {
        const QByteArray path = r.path.split('?').first();
        m_sent.insert(r.verb + ' ' + path, r.body);
        if (m_files.contains(path))
            return m_files.value(path);
        const QByteArray user = "{'user':{'username':'eve','accessToken':'t','type':'" + m_userType + "'}}";
        if (path == "/login" || path == "/api/authorize")
            return {200, json(user)};
        if (path == "/api/libraries")
            return {200, json("{'libraries':[{'id':'books','mediaType':'book'},"
                              "{'id':'pods','mediaType':'podcast','folders':[{'id':'f','fullPath':'/podcasts'}]}]}")};
        return {200, "{}"};
    }
    struct App
    {
        AbsClient abs;
        MediaStore store;
        ProgressSync sync{&abs};
        DownloadManager downloads{&abs, &store};
        Podcasts pods{&abs, &sync, &downloads};
    };
    bool signIn(App &a)
    {
        QSignalSpy shows(&a.pods, &Podcasts::showsChanged);
        a.abs.login(m_server.url(), "eve", "pw");
        return QTest::qWaitFor([&] { return shows.size() >= 2; });   // libraries, then the shows in them
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("podcasts");
        m_server.answer = [this](const FakeServer::Request &r) { return answer(r); };
    }
    void init()
    {
        QSettings().clear();
        const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir(data).removeRecursively();
        QDir().mkpath(data);
        m_server.log.clear();
        m_sent.clear();
        m_files.clear();
        m_userType = "root";
        m_server.setUp(false);
        m_server.setUp(true);
    }

    void subscribing()
    {
        m_files["/api/podcasts/feed"] = {200, json("{'podcast':{'metadata':{'title':'../A/B: C?','explicit':'false','image':'http://x/i.jpg'},'episodes':["
            "{'title':'old','publishedAt':1,'enclosure':{'url':'u1'}},{'title':'e5','publishedAt':5,'enclosure':{'url':'u5'}},"
            "{'title':'e3','publishedAt':3,'enclosure':{'url':'u3'}},{'title':'e4','publishedAt':4,'enclosure':{'url':'u4'}}]}}")};
        m_files["/api/podcasts"] = {200, json("{'id':'new'}")};
        App a;
        QVERIFY(signIn(a));
        QVERIFY(a.pods.canManage());
        QSignalSpy subscribed(&a.pods, &Podcasts::subscribed);
        a.pods.subscribe("http://feed", "books");   // not a podcast library: the one that is gets it
        QVERIFY(subscribed.wait());
        const QJsonDocument made = QJsonDocument::fromJson(m_sent["POST /api/podcasts"]);
        QCOMPARE(made["libraryId"].toString(), QString("pods"));
        QCOMPARE(made["folderId"].toString(), QString("f"));
        QCOMPARE(made["path"].toString(), QString("/podcasts/A B C"));   // inside the folder, whatever the title
        QCOMPARE(made["media"]["autoDownloadEpisodes"].toBool(), true);
        QCOMPARE(made["media"]["metadata"]["explicit"].toBool(true), false);
        QTRY_VERIFY(m_sent.contains("POST /api/podcasts/new/download-episodes"));
        const QJsonArray asked = QJsonDocument::fromJson(m_sent["POST /api/podcasts/new/download-episodes"]).array();
        QCOMPARE(asked.size(), 3);
        QCOMPARE(asked[0]["title"].toString(), QString("e5"));
        QCOMPARE(asked[2]["title"].toString(), QString("e3"));
        QCOMPARE(a.pods.showWith("http://feed"), QString("new"));
        QCOMPARE(a.pods.fetching().size(), 3);

        a.pods.setSubscribed("new", false);
        QTRY_COMPARE(a.pods.shows()["new"].toMap()["subscribed"].toBool(), false);
        QCOMPARE(QJsonDocument::fromJson(m_sent["PATCH /api/items/new/media"])["autoDownloadEpisodes"].toBool(true), false);
        a.pods.subscribe("http://feed");   // there already: only switched on again
        QTRY_COMPARE(a.pods.shows()["new"].toMap()["subscribed"].toBool(), true);
        QCOMPARE(m_server.count("POST /api/podcasts"), 1);
    }
    void onlyAdminsManage()
    {
        m_userType = "user";
        App a;
        QVERIFY(signIn(a));
        QVERIFY(!a.pods.canManage());
        a.pods.subscribe("http://feed");
        QTest::qWait(100);
        QCOMPARE(m_server.count("POST /api/podcasts/feed"), 0);
    }
    void newEpisodesAndPlayed()
    {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        recent({episode("a", now, 1), episode("b", now, 2), episode("longago", 5, 3)});
        App a;
        QVERIFY(signIn(a));
        QTRY_COMPARE(a.pods.recent().size(), 2);
        QCOMPARE(a.pods.recent()[0].toMap()["episodeId"].toString(), QString("b"));   // newest first
        QCOMPARE(a.pods.freshShows(), QStringList{"show"});
        QSignalSpy changed(&a.pods, &Podcasts::recentChanged);
        a.sync.record({{"itemId", "show"}, {"episodeId", "b"}, {"duration", 100}}, 40, 0, false);
        QTRY_COMPARE(a.sync.pendingCount(), 0);
        QCOMPARE(changed.size(), 0);   // a place alone leaves the shelf as it is

        m_server.setUp(false);
        a.sync.record({{"itemId", "show"}, {"episodeId", "b"}, {"duration", 100}}, 100, 0, true);
        QCOMPARE(a.pods.recent().size(), 1);   // offline, at once
        const QVariantMap item{{"id", "show"}, {"media", QVariantMap{{"episodes", QVariantList{
            QVariantMap{{"id", "a"}, {"publishedAt", 1}}, QVariantMap{{"id", "b"}, {"publishedAt", 2}}}}}}};
        QCOMPARE(a.pods.episodes(item).size(), 2);
        QCOMPARE(a.pods.episodes(item).first().toMap()["id"].toString(), QString("b"));
        QCOMPARE(a.pods.episodes(item, "unplayed").size(), 1);
        QCOMPARE(a.pods.episodes(item, "downloaded").size(), 0);
        QTRY_VERIFY(!a.abs.online());
        m_server.setUp(true);
        a.abs.restoreSession();
        QTRY_COMPARE(a.sync.pendingCount(), 0);
        QCOMPARE(QJsonDocument::fromJson(m_sent["PATCH /api/me/progress/show/b"])["isFinished"].toBool(), true);
    }
    void newEpisodesGoToThisDeviceOnce()
    {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        recent({episode("before", now - 1000, 1)});
        App a;
        QVERIFY(signIn(a));
        QTRY_COMPARE(a.pods.recent().size(), 1);
        a.pods.setKeepsNew("show", true);
        recent({episode("before", now - 1000, 1), episode("next", now + 60000, 2)});
        a.pods.refresh();
        QTRY_VERIFY(m_server.count("GET /api/items/show") > 0 || a.downloads.isQueued("show", "next"));
        QVERIFY(!a.downloads.isQueued("show", "before"));
        a.downloads.cancelAll();   // the user doesn't want it: it stays away
        a.pods.refresh();
        QTest::qWait(300);
        QVERIFY(!a.downloads.isQueued("show", "next"));
    }
    void olderEpisodes()
    {
        m_files["/api/libraries/pods/items"] = {200, json("{'results':[{'id':'show','media':{'autoDownloadEpisodes':false,'metadata':{'title':'Show','feedUrl':'http://feed'}}}]}")};
        m_files["/api/podcasts/feed"] = {200, json("{'podcast':{'metadata':{},'episodes':[{'title':'has guid','guid':'g1','enclosure':{'url':'moved'}},"
            "{'title':'has url','enclosure':{'url':'u1'}},{'title':'missing','guid':'g3','durationSeconds':60,'enclosure':{'url':'u3'}}]}}")};
        App a;
        QVERIFY(signIn(a));
        QSignalSpy loaded(&a.pods, &Podcasts::feedLoaded);
        a.pods.loadFeed({{"id", "show"}, {"media", QVariantMap{{"metadata", QVariantMap{{"feedUrl", "http://feed"}}}, {"episodes", QVariantList{
            QVariantMap{{"guid", "g1"}}, QVariantMap{{"enclosure", QVariantMap{{"url", "u1"}}}}}}}}});
        QVERIFY(loaded.wait());
        const QVariantList older = loaded[0][1].toList();
        QCOMPARE(older.size(), 1);
        m_files["/api/items/show"] = {200, json("{'media':{'metadata':{'title':'Show'},'episodes':[]}}")};
        QSignalSpy said(&a.pods, &Podcasts::said), done(&a.pods, &Podcasts::episodesChanged);
        a.pods.fetchEpisode("show", older[0].toMap());
        QCOMPARE(a.pods.fetching(), QStringList{"u3"});
        QVERIFY(done.wait(8000));
        QVERIFY(a.pods.fetching().isEmpty());
        QCOMPARE(said.size(), 1);   // off the server's list, but not in the show: it failed
    }
    void anotherAccountStartsEmpty()
    {
        recent({episode("a", QDateTime::currentMSecsSinceEpoch(), 1)});
        App a;
        QVERIFY(signIn(a));
        QTRY_COMPARE(a.pods.recent().size(), 1);
        a.abs.logout();
        QTRY_VERIFY(a.pods.recent().isEmpty());
        QVERIFY(a.pods.shows().isEmpty());
        QVERIFY(!a.pods.canManage());
    }
};

QTEST_MAIN(PodcastsTest)
#include "test_podcasts.moc"
