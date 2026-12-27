// Tests for music without the server: liked songs and plays that wait for it (NavidromeSync), and lists
// kept on this device (OfflineMusic), against a fake music server.
#include <QDir>
#include <QJsonArray>
#include <QSettings>
#include <QStandardPaths>
#include <QTest>
#include <QUrlQuery>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "downloads/DownloadManager.h"
#include "library/MixPlaylists.h"
#include "library/OfflineMusic.h"
#include "media/MediaStore.h"
#include "media/MediaWorker.h"
#include "sources/NavidromeSource.h"

class OfflineTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;
    QStringList m_playlist, m_starred, m_calls;   // calls: "star 3", "scrobble 1 <time>"

    static QString data() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); }
    static QJsonArray songs(const QStringList &ids)
    {
        QJsonArray out;
        for (const QString &id : ids)
            out.append(QJsonObject{{"id", id}, {"title", "Song " + id}, {"artist", "A"}, {"suffix", "mp3"}, {"duration", 3}});
        return out;
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("offline");
        m_server.answer = [this](const FakeServer::Request &r) -> FakeServer::Reply {
            const QUrl url(QString::fromUtf8(r.path));
            const QString method = url.path().section('/', -1), id = QUrlQuery(url).queryItemValue("id");
            if (method == "download" || method == "getCoverArt")
                return {200, "audio " + id.toUtf8()};
            QJsonObject body{{"status", "ok"}};
            if (method == "getPlaylist")
                body["playlist"] = QJsonObject{{"entry", songs(m_playlist)}};
            else if (method == "getStarred2")
                body["starred2"] = QJsonObject{{"song", songs(m_starred)}};
            else if (method == "getSong")
                body["song"] = songs({id})[0];
            else if (method == "star" && id == "gone")
                body = {{"status", "failed"}, {"error", QJsonObject{{"code", 70}}}};
            else if (method == "star" || method == "unstar" || method == "scrobble")
                m_calls.append((method + ' ' + id + ' ' + QUrlQuery(url).queryItemValue("time")).trimmed());
            return {200, QJsonDocument(QJsonObject{{"subsonic-response", body}}).toJson()};
        };
    }
    void init()
    {
        QDir(data()).removeRecursively();
        QDir(MediaWorker::cacheDir()).removeRecursively();
        QDir().mkpath(data());
        QSettings().clear();
        QSettings().setValue("navidrome/url", m_server.url());
        QSettings().setValue("navidrome/user", "eve");
        QSettings().setValue("navidrome/salt", "s");
        QSettings().setValue("navidrome/token", "secret");
        m_server.setUp(true);
        m_playlist = m_starred = m_calls = QStringList();
    }
    void likesAndPlaysWaitForTheServer()
    {
        m_starred = {"9"};
        {
            NavidromeSource nd;
            QTRY_VERIFY(nd.isLiked("nd:9"));
            m_server.setUp(false);
            nd.setLiked("nd:gone", true);
            nd.setLiked("nd:1", true);
            nd.setLiked("nd:2", true);
            nd.setLiked("nd:2", false);   // only the last word is sent
            nd.setLiked("nd:9", false);
            nd.scrobble("nd:1");
            QTest::qWait(100);
            QVERIFY(m_calls.isEmpty());
        }
        const qint64 later = QDateTime::currentMSecsSinceEpoch();
        QTest::qWait(20);
        QFile f(data() + "/navidrome.json");
        QVERIFY(f.open(QIODevice::ReadOnly) && !f.readAll().contains("secret"));
        m_server.setUp(true);
        NavidromeSource nd;
        QVERIFY(nd.isLiked("nd:1") && !nd.isLiked("nd:9"));   // before the server has answered
        QTRY_COMPARE(m_calls.size(), 4);
        QCOMPARE(m_calls.mid(0, 3), QStringList({"star 1", "unstar 2", "unstar 9"}));
        const QString play = m_calls[3];
        QVERIFY(play.startsWith("scrobble 1 ") && play.section(' ', 2).toLongLong() <= later);   // when it was heard
        QTest::qWait(100);
        QCOMPARE(m_calls.size(), 4);
        nd.signOut();
        QVERIFY(!f.exists());
    }
    void aKeptPlaylistFollowsTheServer()
    {
        m_playlist = {"1", "2"};
        m_starred = {"2"};
        AbsClient abs;
        MediaStore store;
        DownloadManager d(&abs, &store);
        NavidromeSource nd;
        MixPlaylists mixes;
        d.setSongLookup([&](const QString &id, auto done) { nd.downloadSpec(id, done); });
        OfflineMusic offline(&nd, &mixes, &d);
        d.download("nd:7");   // on its own
        offline.keep("playlist", "p", "Mine");
        offline.keep("liked", "", "Liked songs");
        QTRY_COMPARE(d.count(), 3);
        QCOMPARE(offline.songs("playlist", "p").size(), 2);
        QCOMPARE(offline.songs("all").size(), 3);
        QVERIFY(offline.songs("playlist", "p")[0].toMap().value("cover").toString().startsWith("file:"));
        m_playlist = {"3", "7"};   // 1 and 2 went, 2 is still liked
        offline.refresh();
        QTRY_VERIFY(d.isDownloaded("nd:3") && !d.isDownloaded("nd:1") && d.isDownloaded("nd:2"));
        offline.drop("playlist", "p");
        QVERIFY(!d.isDownloaded("nd:3") && d.isDownloaded("nd:7"));
        m_server.setUp(false);
        offline.refresh();
        QTest::qWait(100);
        QVERIFY(d.isDownloaded("nd:2"));   // no answer isn't an empty list
        OfflineMusic again(&nd, &mixes, &d);
        QVERIFY(again.keeps("liked", "") && !again.keeps("playlist", "p"));
        QFile f(data() + "/offline.json");
        QVERIFY(f.open(QIODevice::ReadOnly) && !f.readAll().contains("secret"));
    }
};

QTEST_GUILESS_MAIN(OfflineTest)
#include "test_offline.moc"
