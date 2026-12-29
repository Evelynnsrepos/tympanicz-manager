// Tests for everything that talks to Audiobookshelf, against a fake server: signing in and staying signed in
// (AbsClient), the progress queue (ProgressSync), downloads (DownloadManager) and ebooks (EbookReader).
#include <QDateTime>
#include <QDir>
#include <QImage>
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
#include "ebook/EbookReader.h"
#include "media/MediaStore.h"
#include "media/MediaWorker.h"
#include "sync/ProgressSync.h"

class AbsTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;
    QString m_token;        // what the server accepts now
    int m_refreshStatus = 200;
    QByteArray m_refreshBody;
    QHash<QByteArray, QByteArray> m_posted;         // path -> last body
    QHash<QByteArray, FakeServer::Reply> m_files;   // extra answers by path

    static QString data(const QString &path) { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + '/' + path; }

    static QByteArray json(QByteArray text) { return text.replace('\'', '"'); }
    FakeServer::Reply answer(const FakeServer::Request &r)
    {
        const QByteArray path = r.path.split('?').first();
        if (path == "/login") {
            const QByteArray user = QJsonDocument::fromJson(r.body).object().value("username").toString().toUtf8();
            return {200, json("{'user':{'username':'" + user + "','accessToken':'" + m_token.toUtf8() + "','refreshToken':'r1'}}")};
        }
        if (path == "/auth/refresh")
            return {m_refreshStatus, m_refreshBody.isEmpty()
                ? json("{'user':{'accessToken':'" + m_token.toUtf8() + "','refreshToken':'r2'}}") : m_refreshBody};
        if (path == "/logout")
            return {};
        if (path.endsWith("/cover") && !m_files.contains(path))
            return {404, "Not Found"};
        if (!r.head.contains("Bearer " + m_token.toUtf8()) && !r.path.contains("token=" + m_token.toUtf8()))
            return {401, "Unauthorized"};
        if (r.verb == "POST" || r.verb == "PATCH")
            m_posted.insert(path, r.body);
        if (m_files.contains(path))
            return m_files.value(path);
        if (path == "/api/authorize")
            return {200, json("{'user':{'username':'eve'}}")};
        if (path == "/api/libraries")
            return {200, json("{'libraries':[{'id':'lib'}]}")};
        return {200, "{}"};
    }
    bool signIn(AbsClient &abs, const QString &user = "eve")
    {
        QSignalSpy libs(&abs, &AbsClient::librariesChanged);
        abs.login(m_server.url(), user, "pw");
        return libs.wait();
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("abs");
        m_server.answer = [this](const FakeServer::Request &r) { return answer(r); };
    }
    void init()
    {
        QSettings().clear();
        QDir(data("")).removeRecursively();
        QDir(MediaWorker::cacheDir()).removeRecursively();
        QDir().mkpath(data(""));
        m_server.log.clear();
        m_files.clear();
        m_token = "t1";
        m_refreshStatus = 200;
        m_refreshBody.clear();
        m_server.setUp(false);
        m_server.setUp(true);
    }

    // ---- signing in and staying signed in ----
    void failedSecondAccountLeavesTheFirstAlone()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        QSignalSpy error(&abs, &AbsClient::errorChanged);
        abs.login("http://127.0.0.1:1", "bob", "pw");
        QTRY_VERIFY(!abs.error().isEmpty());
        QVERIFY(abs.online());   // the wrong address was bob's
        QCOMPARE(abs.serverUrl(), m_server.url());
        QCOMPARE(abs.username(), QString("eve"));
        QVERIFY(abs.loggedIn());
    }
    void comesBackOnlineByItself()
    {
        { AbsClient abs; QVERIFY(signIn(abs)); }
        m_server.setUp(false);
        AbsClient abs;
        abs.restoreSession();
        QTRY_VERIFY(!abs.online());
        QVERIFY(abs.loggedIn());
        auto *retry = abs.findChild<QTimer *>("retry");
        QVERIFY(retry && retry->isActive());
        retry->setInterval(50);
        QSignalSpy libs(&abs, &AbsClient::librariesChanged);
        m_server.setUp(true);
        QTRY_VERIFY(abs.online());
        QTRY_VERIFY(!abs.libraries().isEmpty());
        QVERIFY(!retry->isActive());
    }
    void aProxyWithoutItsServerIsOffline()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        m_files["/api/libraries"] = {502, "<html>Bad Gateway</html>"};
        abs.fetchLibraries();
        QTRY_VERIFY(!abs.online());
        QVERIFY(abs.loggedIn());
    }
    void aBrokenRefreshIsNotASignOut_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<bool>("stays");
        QTest::newRow("proxy error") << 502 << QByteArray("Bad Gateway") << true;
        QTest::newRow("too many requests") << 429 << QByteArray("slow down") << true;
        QTest::newRow("some other page") << 200 << QByteArray("<html>Hotel wifi</html>") << true;
        QTest::newRow("really refused") << 401 << QByteArray("no") << false;
    }
    void aBrokenRefreshIsNotASignOut()
    {
        QFETCH(int, status);
        QFETCH(QByteArray, body);
        QFETCH(bool, stays);
        { AbsClient abs; QVERIFY(signIn(abs)); }
        m_token = "t2";   // t1 has expired
        m_refreshStatus = status;
        m_refreshBody = body;
        AbsClient abs;
        abs.restoreSession();
        QTRY_VERIFY(m_server.count("POST /auth/refresh") > 0);
        QTest::qWait(100);
        QCOMPARE(abs.loggedIn(), stays);
        QCOMPARE(abs.accounts().size(), stays ? 1 : 0);
    }
    void signOutEndsTheSessionOnTheServer()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        QByteArray head;
        m_server.answer = [&](const FakeServer::Request &r) { if (r.path == "/logout") head = r.head; return answer(r); };
        abs.logout();
        QTRY_VERIFY(!head.isEmpty());
        m_server.answer = [this](const FakeServer::Request &r) { return answer(r); };
        QVERIFY(head.toLower().contains("x-refresh-token: r1"));
    }
    void lateAnswerOfTheOldAccountIsIgnored()
    {
        AbsClient abs;
        QVERIFY(signIn(abs, "bob"));
        QVERIFY(signIn(abs, "eve"));
        m_files["/api/libraries"] = {200, json("{'libraries':[{'id':'old'}]}")};
        abs.fetchLibraries();
        abs.switchAccount(0);
        m_files.clear();   // the answers from here on are bob's
        QTRY_VERIFY(!abs.busy());
        QCOMPARE(abs.libraries().value(0).toMap().value("id").toString(), QString("lib"));
    }
    void bookmarkAtTheSameSecondIsReplaced()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        for (const char *title : {"one", "two"}) {
            m_files["/api/me/item/b/bookmark"] = {200, json(QByteArray("{'libraryItemId':'b','time':5,'title':'") + title + "'}")};
            QSignalSpy changed(&abs, &AbsClient::bookmarksChanged);
            abs.addBookmark("b", 5, title);
            QVERIFY(changed.wait());
        }
        QCOMPARE(abs.bookmarksFor("b").size(), 1);
        QCOMPARE(abs.bookmarksFor("b").first().toMap().value("title").toString(), QString("two"));
    }

    // ---- progress ----
    void oneBadRecordDoesNotHoldUpTheRest()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        m_files["/api/me/progress/a-gone"] = {404, "Not Found"};
        m_files["/api/me/progress/b-broken"] = {500, "oops"};
        ProgressSync sync(&abs);
        for (const char *id : {"a-gone", "b-broken", "c-fine"})
            sync.record({{"itemId", id}, {"duration", 100.0}}, 42, 5, false);
        QTRY_COMPARE(m_server.count("PATCH /api/me/progress/c-fine"), 1);
        QTRY_COMPARE(sync.pendingCount(), 2);   // tried again later
        QCOMPARE(sync.resumeTime("a-gone", {}), 42.0);
    }
    void progressStaysWithItsAccount()
    {
        AbsClient abs;
        QVERIFY(signIn(abs, "bob"));
        ProgressSync sync(&abs);
        m_server.setUp(false);
        sync.record({{"itemId", "x"}, {"duration", 100.0}}, 42, 5, false);
        QTRY_VERIFY(!abs.online());
        m_server.setUp(true);
        QVERIFY(signIn(abs, "eve"));
        QTest::qWait(200);
        QCOMPARE(m_server.count("PATCH /api/me/progress/x"), 0);   // that was bob listening
        QCOMPARE(sync.resumeTime("x", {}), 0.0);
        QCOMPARE(sync.pendingCount(), 0);
        abs.switchAccount(0);
        QCOMPARE(sync.resumeTime("x", {}), 42.0);
        QTRY_COMPARE(m_server.count("PATCH /api/me/progress/x"), 1);
    }
    void listeningOfflineIsCountedLater()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        ProgressSync sync(&abs);
        m_server.setUp(false);
        const QVariantMap info{{"itemId", "x"}, {"title", "T"}, {"duration", 100.0}};
        sync.record(info, 15, 15, false);
        QTRY_VERIFY(!abs.online());
        sync.record(info, 30, 15, false);
        QVariantMap streamed = info;
        streamed["sessionId"] = "s1";
        streamed["itemId"] = "y";
        sync.record(streamed, 60, 20, false);   // had a session, but the server is gone
        QTest::qWait(100);
        abs.addBookmark("x", 5, "here");
        QTRY_COMPARE(abs.bookmarksFor("x").size(), 1);
        m_posted.clear();
        m_server.setUp(true);
        abs.restoreSession();
        QTRY_VERIFY(m_posted.contains("/api/session/local-all"));
        const QJsonArray sessions = QJsonDocument::fromJson(m_posted["/api/session/local-all"])["sessions"].toArray();
        QCOMPARE(sessions.size(), 2);
        QCOMPARE(sessions[0]["timeListening"].toDouble(), 30.0);
        QCOMPARE(sessions[0]["libraryItemId"].toString(), QString("x"));
        QCOMPARE(sessions[1]["timeListening"].toDouble(), 20.0);
        QTRY_VERIFY(m_posted["/api/me/item/x/bookmark"].contains("here"));
        QTest::qWait(100);
        const int before = m_server.count("POST /api/session/local-all");
        sync.flush();
        QTest::qWait(100);
        QCOMPARE(m_server.count("POST /api/session/local-all"), before);   // nothing new
    }
    void progressFromOlderVersionsIsKept()
    {
        QFile f(data("progress.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(json("{'local':{'x':{'itemId':'x','currentTime':7,'lastUpdate':1}},'pending':{'x':{'itemId':'x','currentTime':7,'lastUpdate':1}}}"));
        f.close();
        AbsClient abs;
        ProgressSync sync(&abs);
        QVERIFY(signIn(abs));
        QCOMPARE(sync.resumeTime("x", {}), 7.0);
        QTRY_COMPARE(m_server.count("PATCH /api/me/progress/x"), 1);
        QTRY_COMPARE(sync.pendingCount(), 0);
    }

    // ---- downloads ----
    void bookWithoutACoverDownloads()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        MediaStore store;
        DownloadManager d(&abs, &store);
        addBook("b1", 2);
        d.download("b1");
        QTRY_VERIFY(d.isDownloaded("b1"));
        QCOMPARE(d.error(), QString());
        QCOMPARE(d.localInfo("b1").value("tracks").toList().size(), 2);
        QVERIFY(QFile::exists(data("media/b1/track_001.mp3")));
    }
    void loginExpiringDuringADownload()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        MediaStore store;
        DownloadManager d(&abs, &store);
        addBook("b1", 3);
        m_server.answer = [this](const FakeServer::Request &r) {
            const FakeServer::Reply a = answer(r);
            if (r.path.startsWith("/f/b1/0"))
                m_token = "t2";   // the hour is over
            return a;
        };
        d.download("b1");
        QTRY_VERIFY(d.queue().isEmpty());
        m_server.answer = [this](const FakeServer::Request &r) { return answer(r); };
        QCOMPARE(d.error(), QString());
        QVERIFY(d.isDownloaded("b1"));
    }
    void cancelLeavesTheLastDownloadAlone()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        MediaStore store;
        DownloadManager d(&abs, &store);
        addBook("b1", 1);
        m_files["/api/items/b1/cover"] = {200, "jpg"};
        d.download("b1");
        QTRY_VERIFY(d.isDownloaded("b1"));
        QVERIFY(QFile::exists(data("media/b1/cover.jpg")));
        d.download("b2");
        d.cancel("b2");   // before its first file
        QVERIFY(QFile::exists(data("media/b1/cover.jpg")));
        QVERIFY(QFile::exists(data("media/b1/track_000.mp3")));
        QVERIFY(d.queue().isEmpty());
    }
    void leftoversOfAnInterruptedDownloadAreRemoved()
    {
        QDir().mkpath(data("media/half"));
        QFile f(data("media/half/track_000.mp3.part"));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(QByteArray(1000, 'x')) == 1000);
        f.close();
        AbsClient abs;
        MediaStore store;
        DownloadManager d(&abs, &store);
        QCOMPARE(d.bytesUsed(), 0);
        QVERIFY(!QFile::exists(data("media/half")));
    }
    void storageLimitCountsTheEpisodeNotThePodcast()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        MediaStore store;
        DownloadManager d(&abs, &store);
        d.setStorageLimitMb(100);
        m_files["/api/items/pod"] = {200, json("{'id':'pod','size':9000000000,'mediaType':'podcast','media':{'metadata':{'title':'P'},'episodes':["
            "{'id':'e1','title':'E','size':1000,'audioTrack':{'contentUrl':'/f/pod/0','duration':3,'metadata':{'ext':'.mp3'}}}]}}")};
        m_files["/f/pod/0"] = {200, "audio"};
        d.download("pod", "e1");
        QTRY_VERIFY(d.queue().isEmpty());
        QCOMPARE(d.error(), QString());
        QVERIFY(d.isDownloaded("pod", "e1"));
    }

    void aDownloadGoesOnAfterARestart()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        addBook("b1", 2);
        {
            MediaStore store;
            DownloadManager d(&abs, &store);
            m_files["/f/b1/1"] = {200, "au", 6};   // breaks off
            d.download("b1", {}, "T");
            QTRY_VERIFY(d.waiting());
            QCOMPARE(d.error(), QString());
        }
        QVERIFY(QFile::exists(data("media/b1/track_000.mp3")));
        const int before = m_server.count("GET /f/b1/0");
        m_files["/f/b1/1"] = {200, "audio1"};
        MediaStore store;
        DownloadManager d(&abs, &store);
        QCOMPARE(d.queue().size(), 1);
        QCOMPARE(d.queue().first().toMap().value("title").toString(), QString("T"));
        d.resume();
        QTRY_VERIFY(d.isDownloaded("b1"));
        QCOMPARE(m_server.count("GET /f/b1/0"), before);   // was there already
        QVERIFY(d.queue().isEmpty());
    }
    void partOfABookThenTheRest()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        MediaStore store;
        DownloadManager d(&abs, &store);
        addBook("b1", 6);   // six files of one second
        d.downloadPart("b1", {}, 3.0, 4.0);
        QTRY_VERIFY(!d.parts("b1").isEmpty());
        QVERIFY(!d.isDownloaded("b1"));
        QVERIFY(QFile::exists(data("media/b1/track_003.mp3")) && !QFile::exists(data("media/b1/track_000.mp3")));
        const QVariantList tracks = d.localInfo("b1").value("tracks").toList();
        QVERIFY(tracks[3].toMap().value("url").toUrl().isLocalFile());
        QVERIFY(tracks[0].toMap().value("url").toUrl().toString().contains("token=t1"));
        QCOMPARE(d.downloads().size(), 1);
        d.downloadPart("b1", {}, 4.0, 4.5);
        QTRY_COMPARE(d.parts("b1").value(0).toMap().value("to").toDouble(), 4.5);
        QCOMPARE(d.parts("b1").size(), 1);
        d.download("b1");
        QTRY_VERIFY(d.isDownloaded("b1"));
        QCOMPARE(d.downloads().size(), 1);
        QCOMPARE(m_server.count("GET /f/b1/3"), 1);
        d.remove("b1");
        QCOMPARE(d.bytesUsed(), 0);
        d.download("b1");
        QTRY_VERIFY(d.isDownloaded("b1"));
        QVERIFY(QFile::exists(data("media/b1/track_003.mp3")));
    }
    // The computer goes on making a book whose first chapter is on the phone already.
    void aDownloadedBookGetsItsNewChapters()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        MediaStore store;
        DownloadManager d(&abs, &store);
        addBook("b1", 1);
        d.download("b1");
        QTRY_VERIFY(d.isDownloaded("b1"));
        QSignalSpy grew(&d, &DownloadManager::grew);
        bool asked = false;
        d.refresh("b1", [&] { asked = true; });
        QTRY_VERIFY(asked);
        QCOMPARE(grew.size(), 0);   // nothing new

        addBook("b1", 7);
        d.refresh("b1", [] {});
        QTRY_COMPARE(grew.size(), 1);
        QVERIFY(!d.isDownloaded("b1"));   // not all of it now
        QCOMPARE(d.parts("b1").size(), 1);
        QCOMPARE(d.parts("b1").value(0).toMap().value("to").toDouble(), 1.0);
        QVariantList tracks = d.localInfo("b1").value("tracks").toList();
        QCOMPARE(tracks.size(), 7);
        QVERIFY(tracks[0].toMap().value("url").toUrl().isLocalFile());
        QVERIFY(tracks[4].toMap().value("url").toUrl().toString().contains("/f/b1/4?token=t1"));
        d.downloadPart("b1", {}, 3.0, 4.0);   // two chapters, one after the other
        d.downloadPart("b1", {}, 6.0, 7.0);
        d.downloadPart("b1", {}, 6.0, 7.0);
        QCOMPARE(d.queue().size(), 2);
        QTRY_VERIFY(d.queue().isEmpty());
        QCOMPARE(d.parts("b1").size(), 3);
        QVERIFY(!QFile::exists(data("media/b1/track_001.mp3")));

        // A chapter is made into a gap: the files stay with their chapters.
        const QByteArray before = m_files["/api/items/b1"].body;
        m_files["/f/b1/gap"] = {200, "gap"};
        QJsonObject item = QJsonDocument::fromJson(before).object(), media = item["media"].toObject();
        QJsonArray all = media["tracks"].toArray();
        all.insert(1, QJsonObject{{"contentUrl", "/f/b1/gap"}, {"duration", 1}, {"metadata", QJsonObject{{"ext", ".mp3"}}}});
        for (int i = 0; i < all.size(); ++i) {
            QJsonObject t = all[i].toObject();
            t["startOffset"] = i;
            all[i] = t;
        }
        media["tracks"] = all;
        item["media"] = media;
        m_files["/api/items/b1"] = {200, QJsonDocument(item).toJson()};
        d.refresh("b1", [] {});
        QTRY_COMPARE(grew.size(), 2);
        tracks = d.localInfo("b1").value("tracks").toList();
        QCOMPARE(tracks.size(), 8);
        QVERIFY(tracks[4].toMap().value("url").toString().endsWith("track_003.mp3"));
        QCOMPARE(d.parts("b1").value(1).toMap().value("from").toDouble(), 4.0);
        d.download("b1");
        QTRY_VERIFY(d.isDownloaded("b1"));
        const auto content = [&](int i) {
            QFile f(d.localInfo("b1").value("tracks").toList()[i].toMap().value("url").toUrl().toLocalFile());
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        QByteArray heard;
        for (int i = 0; i < 8; ++i)
            heard += content(i);
        QCOMPARE(heard, QByteArray("audio0gapaudio1audio2audio3audio4audio5audio6"));

        m_files["/api/items/b1"] = {200, before};   // one is gone there: what is here stays
        d.refresh("b1", [&] { asked = false; });
        QTRY_VERIFY(!asked);
        QVERIFY(d.isDownloaded("b1"));
    }
    void keepsAheadWhileListening()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        MediaStore store;
        DownloadManager d(&abs, &store);
        addBook("b1", 3);
        d.listening("b1", {}, 0.5, 3);
        QVERIFY(d.queue().isEmpty());   // off
        d.setKeepAheadMinutes(60);
        d.listening("b1", {}, 1.5, 3);
        QTRY_VERIFY(!d.parts("b1").isEmpty());
        QVERIFY(!QFile::exists(data("media/b1/track_000.mp3")));
        d.listening("b1", {}, 2.0, 3);
        QVERIFY(d.queue().isEmpty());   // already there
    }
    void songsAndEbooksDownloadToo()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        MediaStore store;
        DownloadManager d(&abs, &store);
        bool there = false;
        d.setSongLookup([&](const QString &, std::function<void(const QVariantMap &)> done) {
            done(there ? QVariantMap{{"title", "S"}, {"ext", ".opus"}, {"duration", 3}, {"url", m_server.url() + "/song?token=t1"}, {"mediaType", "music"}} : QVariantMap());
        });
        m_files["/song"] = {200, "opus"};
        d.downloadForList({QVariantMap{{"itemId", "nd:1"}, {"title", "S"}}});
        QVERIFY(d.waiting() && d.queue().size() == 1);   // its server is away
        m_files["/api/items/e"] = {200, json("{'id':'e','mediaType':'book','media':{'metadata':{'title':'E'},'tracks':[],'ebookFile':{'ebookFormat':'epub'}}}")};
        m_files["/api/items/e/ebook"] = {200, "epub"};
        there = true;
        d.download("e");   // starts at once, and the song comes after it
        QTRY_VERIFY(d.isDownloaded("e") && d.isDownloaded("nd:1"));
        QVERIFY(!d.pinned("nd:1") && d.pinned("e"));
        QVERIFY(d.localInfo("e").isEmpty());
        EbookReader reader(&abs);
        QString got;
        reader.fetch("e", "epub", [&](const QString &file) { got = file; });
        QCOMPARE(got, data("media/e/ebook.epub"));
    }

    // ---- ebooks ----
    void ebookOpensAfterTheLoginExpired()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        EbookReader reader(&abs);
        m_files["/api/items/e/ebook"] = {200, "not a zip"};
        m_token = "t2";
        QString got = "nothing";
        reader.fetch("e", "epub", [&](const QString &file) { got = file; });
        QTRY_VERIFY(got != "nothing");
        QVERIFY2(QFile::exists(got), qPrintable(reader.error()));
        // A damaged file is not kept, so the next try can work.
        reader.openItem("e", "E", "epub");
        QTRY_VERIFY(!reader.error().isEmpty());
        QVERIFY(!QFile::exists(got));
    }

    // ---- comics ----
    void comicOpensAndKeepsThePage()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        // A real RAR 5 with, in this order: .hidden.png, ComicInfo.xml, "page 1.png" (1 px wide), "page 10.png" (10 px), "page 2.png" (2 px)
        const QByteArray rar = QByteArray::fromBase64("UmFyIRoHAQDz4YLrCwEFBwAGAQGAgIAAegVz2SkCAwuBAASBAKSDAoMW3IyAAAELLmhpZGRlbi5wbmcKAxO2nTJrdGMCDHgka3j8KwIDC4wABIwApIMCboWIXYAAAQ1Db21pY0luZm8ueG1sCgMTtp0yawuaAgw8Q29taWNJbmZvLz44bB9IKAIDC8MABMMApIMCzlkqdYAAAQpwYWdlIDEucG5nCgMTtp0ya8zZAQyJUE5HDQoaCgAAAA1JSERSAAAAAQAAAAEBAAAAADdu+SQAAAAKSURBVHicY2AAAAACAAFIr6RxAAAAAElFTkSuQmCCw98C0ykCAwvEAATEAKSDAvQXTbKAAAELcGFnZSAxMC5wbmcKAxO2nTJrqq3+C4lQTkcNChoKAAAADUlIRFIAAAAKAAAAAQEAAAAAz44C0wAAAAtJREFUeJxjYGAAAAADAAG4rTpjAAAAAElFTkSuQmCCxdQyiygCAwvDAATDAKSDAojqZf2AAAEKcGFnZSAyLnBuZwoDE7adMmvxqgAMiVBORw0KGgoAAAANSUhEUgAAAAIAAAABAQAAAADcWUInAAAACklEQVR4nGNgAAAAAgABSK+kcQAAAABJRU5ErkJggh13VlEDBQQA");
        m_files["/api/items/c/ebook"] = {200, rar};
        m_files["/api/me/progress/c"] = {200, "{}"};
        {
            EbookReader reader(&abs);
            int gaps = 0;   // the phone's reader view closes the book when it is neither busy nor open
            connect(&reader, &EbookReader::busyChanged, &reader, [&] { gaps += !reader.busy() && !reader.isOpen(); });
            reader.openItem("c", "C", "CBR");
            gaps = 0;   // opening closes the book before
            QTRY_COMPARE(reader.chapter(), 0);
            QCOMPARE(gaps, 0);
            QCOMPARE(reader.pages().size(), 3);
            QList<int> widths;
            for (const QString &page : reader.pages())
                widths.append(QImage(QUrl(page).toLocalFile()).width());
            QCOMPARE(widths, QList<int>({1, 2, 10}));
            reader.goTo(1);
            reader.close();   // sends the place
            QTRY_VERIFY(m_posted.contains("/api/me/progress/c"));
            const QJsonObject sent = QJsonDocument::fromJson(m_posted.take("/api/me/progress/c")).object();
            QCOMPARE(sent["ebookLocation"].toString(), QString("2"));
            QCOMPARE(sent["ebookProgress"].toDouble(), 1.0 / 3);
        }
        // The second time nothing is downloaded, and the page read last on another device wins.
        const int downloads = int(m_server.log.filter("/api/items/c/ebook").size());
        const qint64 later = QDateTime::currentMSecsSinceEpoch() + 60000;
        m_files["/api/me/progress/c"] = {200, json("{'ebookProgress':0.6666666666666666,'lastUpdate':" + QByteArray::number(later) + "}")};
        EbookReader reader(&abs);
        reader.openItem("c", "C", "cbr");
        QTRY_COMPARE(reader.chapter(), 2);
        QCOMPARE(int(m_server.log.filter("/api/items/c/ebook").size()), downloads);
        reader.close();   // the last page counts as read to the end
        QTRY_VERIFY(m_posted.contains("/api/me/progress/c"));
        QCOMPARE(QJsonDocument::fromJson(m_posted["/api/me/progress/c"]).object()["ebookProgress"].toDouble(), 1.0);
        // Cut off in the middle: says so, and is fetched again next time.
        m_files["/api/items/d/ebook"] = {200, rar.left(300)};
        reader.openItem("d", "D", "cbr");
        QTRY_VERIFY(!reader.error().isEmpty() && !reader.busy());
        QVERIFY(!reader.isOpen());
        QVERIFY(QDir(data("ebooks")).entryList({"d*"}, QDir::Dirs | QDir::Files).isEmpty());
        // Closed while it is still loading: it must not open later.
        m_files["/api/items/f/ebook"] = {200, rar};
        reader.openItem("f", "F", "cbz");
        QVERIFY(reader.busy());
        reader.close();
        QVERIFY(!reader.busy());
        QTest::qWait(300);
        QVERIFY(!reader.isOpen());
    }

private:
    void addBook(const QByteArray &id, int files)
    {
        QByteArray tracks;
        for (int i = 0; i < files; ++i) {
            const QByteArray n = QByteArray::number(i);
            tracks += (i ? "," : "") + QByteArray("{'contentUrl':'/f/") + id + '/' + n + "','startOffset':" + n
                      + ",'duration':1,'metadata':{'ext':'.mp3'}}";
            m_files["/f/" + id + '/' + n] = {200, "audio" + n};
        }
        m_files["/api/items/" + id] = {200, json("{'id':'" + id + "','size':10,'mediaType':'book','media':{'duration':3,'metadata':{'title':'T'},"
                                                  "'tracks':[" + tracks + "]}}")};
    }
};

QTEST_MAIN(AbsTest)
#include "test_abs.moc"
