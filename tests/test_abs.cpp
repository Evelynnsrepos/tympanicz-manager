// Tests for everything that talks to Audiobookshelf, against a fake server: signing in and staying signed in
// (AbsClient), the progress queue (ProgressSync), downloads (DownloadManager) and ebooks (EbookReader).
#include <QDir>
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
#include "sync/ProgressSync.h"

class AbsTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;
    QString m_token;        // what the server accepts now
    int m_refreshStatus = 200;
    QByteArray m_refreshBody;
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
        DownloadManager d(&abs);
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
        DownloadManager d(&abs);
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
        DownloadManager d(&abs);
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
        DownloadManager d(&abs);
        QCOMPARE(d.bytesUsed(), 0);
        QVERIFY(!QFile::exists(data("media/half")));
    }
    void storageLimitCountsTheEpisodeNotThePodcast()
    {
        AbsClient abs;
        QVERIFY(signIn(abs));
        DownloadManager d(&abs);
        d.setStorageLimitMb(100);
        m_files["/api/items/pod"] = {200, json("{'id':'pod','size':9000000000,'mediaType':'podcast','media':{'metadata':{'title':'P'},'episodes':["
            "{'id':'e1','title':'E','size':1000,'audioTrack':{'contentUrl':'/f/pod/0','duration':3,'metadata':{'ext':'.mp3'}}}]}}")};
        m_files["/f/pod/0"] = {200, "audio"};
        d.download("pod", "e1");
        QTRY_VERIFY(d.queue().isEmpty());
        QCOMPARE(d.error(), QString());
        QVERIFY(d.isDownloaded("pod", "e1"));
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
