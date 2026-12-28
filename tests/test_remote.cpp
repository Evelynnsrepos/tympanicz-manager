// Tests for the controls outside the app: MediaRemote (what the lock screen is told, what its buttons do, phone
// calls) and MediaTree (menus of Android Auto and what a pick plays), against a fake server for books and music.
#include <QDir>
#include <QJsonArray>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrlQuery>
#include <QtEndian>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "app/MediaRemote.h"
#include "app/MediaTree.h"
#include "downloads/DownloadManager.h"
#include "library/LibraryModel.h"
#include "library/MixPlaylists.h"
#include "library/OfflineMusic.h"
#include "media/MediaStore.h"
#include "player/ChannelMixer.h"
#include "player/PlaybackQueue.h"
#include "player/PlayerEngine.h"
#include "sources/NavidromeSource.h"
#include "sync/Handoff.h"

namespace {
QString wav() { return QDir::temp().filePath("tympanicz-remote.wav"); }
QVariantMap info(const QString &id, const QVariantList &chapters = {})
{
    return {{"itemId", id}, {"episodeId", ""}, {"title", "T" + id}, {"author", "A"}, {"duration", 200.0}, {"chapters", chapters},
            {"tracks", QVariantList{QVariantMap{{"url", QUrl::fromLocalFile(wav())}, {"startOffset", 0}, {"duration", 200.0}}}}};
}
const QVariantList kChapters{QVariantMap{{"start", 0.0}, {"end", 100.0}, {"title", "One"}}, QVariantMap{{"start", 100.0}, {"end", 200.0}, {"title", "Two"}}};
}

class RemoteTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;

    // Everything MediaTree reads from, signed in to the fake server.
    struct World {
        PlayerEngine speech, music;
        ChannelMixer mixer{&speech, &music};
        PlaybackQueue sq{"queue"}, mq{"musicQueue"};
        AbsClient abs;
        MediaStore store;
        DownloadManager downloads{&abs, &store};
        LibraryModel library{&abs};
        NavidromeSource nd;
        MixPlaylists mixes;
        OfflineMusic offline{&nd, &mixes, &downloads};
        Handoff handoff{&mixer, &sq, &mq};
        MediaTree tree{{&abs, &library, &nd, &mixes, &offline, &downloads, &handoff}};

        QVariantList rows(const QString &menu, bool *worked = nullptr)
        {
            QVariantList out;
            bool answered = false;
            tree.children(menu, [&](bool ok, const QVariantList &r) {
                answered = true;
                out = r;
                if (worked)
                    *worked = ok;
            });
            if (!QTest::qWaitFor([&] { return answered; }, 15000))
                qWarning("no answer for %s", qPrintable(menu));
            return out;
        }
    };
    static QStringList titles(const QVariantList &rows)
    {
        QStringList out;
        for (const QVariant &r : rows)
            out.append(r.toMap().value("title").toString());
        return out;
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("remote");
        // 200 seconds of silence, 8 kHz mono, 8 bit.
        QFile f(wav());
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray head = QByteArray::fromHex("524946460000000057415645666d74201000000001000100401f0000401f00000100080064617461");
        const quint32 size = qToLittleEndian(quint32(200 * 8000)), all = qToLittleEndian(quint32(200 * 8000 + 36));
        head.replace(4, 4, reinterpret_cast<const char *>(&all), 4);
        f.write(head + QByteArray(reinterpret_cast<const char *>(&size), 4) + QByteArray(200 * 8000, char(128)));

        m_server.answer = [](const FakeServer::Request &r) -> FakeServer::Reply {
            const QUrl url(QString::fromUtf8(r.path));
            const QString path = url.path(), method = path.section('/', -1);
            const auto json = [](const QJsonObject &o) { return FakeServer::Reply{200, QJsonDocument(o).toJson()}; };
            const auto book = [](const QString &id, const QString &title, int tracks) {
                return QJsonObject{{"id", id}, {"mediaType", "book"}, {"media", QJsonObject{{"numTracks", tracks},
                                   {"metadata", QJsonObject{{"title", title}, {"authorName", "Author"}}}}}};
            };
            const QJsonObject podcast{{"id", "p1"}, {"mediaType", "podcast"}, {"media", QJsonObject{{"metadata", QJsonObject{{"title", "Pod"}, {"author", "Host"}}}}}};
            if (path == "/api/authorize")
                return json({{"user", QJsonObject{{"id", "u"}, {"username", "eve"}, {"token", "t"}, {"mediaProgress",
                             QJsonArray{QJsonObject{{"libraryItemId", "b1"}, {"progress", 0.5}}}}}}});
            if (path == "/api/libraries")
                return json({{"libraries", QJsonArray{QJsonObject{{"id", "L1"}, {"name", "Books"}}, QJsonObject{{"id", "L2"}, {"name", "Casts"}}}}});
            if (path == "/api/libraries/L1/items")
                return json({{"results", QJsonArray{book("b1", "Alpha", 3), book("b2", "Only text", 0)}}});
            if (path == "/api/libraries/L2/items")
                return json({{"results", QJsonArray{podcast}}});
            if (path == "/api/items/p1")
                return json({{"media", QJsonObject{{"metadata", QJsonObject{{"title", "Pod"}}}, {"episodes", QJsonArray{
                             QJsonObject{{"id", "e1"}, {"title", "Old"}, {"publishedAt", 1}}, QJsonObject{{"id", "e2"}, {"title", "New"}, {"publishedAt", 2}}}}}}});
            if (path == "/api/me/items-in-progress") {
                QJsonObject cast = podcast;
                cast["recentEpisode"] = QJsonObject{{"id", "e1"}, {"title", "Old"}};
                return json({{"libraryItems", QJsonArray{book("b1", "Alpha", 3), cast}}});
            }
            QJsonObject body{{"status", "ok"}};
            const QJsonArray songs{QJsonObject{{"id", "1"}, {"title", "Song 1"}, {"artist", "A"}}, QJsonObject{{"id", "2"}, {"title", "Song 2"}, {"artist", "A"}}};
            if (method == "getAlbumList2")
                body["albumList2"] = QJsonObject{{"album", QJsonArray{QJsonObject{{"id", "al"}, {"name", "Album"}, {"artist", "A"}}}}};
            else if (method == "getAlbum")
                body["album"] = QJsonObject{{"song", songs}};
            else if (method == "search3")
                body["searchResult3"] = QJsonObject{{"song", songs}};
            return json({{"subsonic-response", body}});
        };
    }
    void init()
    {
        const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir(data).removeRecursively();
        QDir().mkpath(data);
        QSettings().clear();
        QSettings().setValue("navidrome/url", m_server.url());
        QSettings().setValue("navidrome/user", "eve");
        QSettings().setValue("navidrome/salt", "s");
        QSettings().setValue("navidrome/token", "secret");
        if (!m_server.isListening())
            m_server.setUp(true);
    }

    void buttonsWorkOnTheChannelInFront()
    {
        PlayerEngine speech, music;
        ChannelMixer mixer(&speech, &music);
        MediaRemote remote(&mixer);
        QSignalSpy last(&remote, &MediaRemote::playLast), next(&remote, &MediaRemote::nextInQueue);
        remote.command("play");
        QCOMPARE(last.size(), 1);

        speech.load(info("b1", kChapters), false);
        QTRY_COMPARE(remote.state().value("title").toString(), QString("Tb1"));
        QVERIFY(!remote.state().value("playing").toBool() && !remote.state().value("music").toBool());
        QTRY_VERIFY(!speech.buffering());
        remote.command("seek", "5");
        remote.command("next");   // a book: the next chapter
        QTRY_COMPARE(speech.position(), 100.0);
        QCOMPARE(remote.state().value("chapter").toString(), QString("Two"));
        remote.command("back");
        QTRY_COMPARE(speech.position(), 90.0);
        remote.command("seek", "42.5");
        QTRY_COMPARE(speech.position(), 42.5);
        QCOMPARE(next.size(), 0);

        music.load(info("nd:1"), false);
        QCOMPARE(remote.state().value("other").toString(), QString("Tnd:1"));
        remote.command("switch");
        QCOMPARE(remote.state().value("title").toString(), QString("Tnd:1"));
        remote.command("next");   // music: the next song
        QCOMPARE(next.size(), 1);
    }
    void aPhoneCallPausesAndResumesWhatPlayed()
    {
        PlayerEngine speech, music;
        ChannelMixer mixer(&speech, &music);
        MediaRemote remote(&mixer);
        speech.load(info("b1"), false);
        music.load(info("nd:1"), true);
        QTRY_VERIFY(music.playing());
        remote.command("interrupt");
        QTRY_VERIFY(!music.playing());
        remote.command("interrupt");   // another one on top
        remote.command("resume");
        QTRY_VERIFY(music.playing());
        QVERIFY(!speech.playing());   // was paused before the call
        remote.command("interrupt");
        QTRY_VERIFY(!music.playing());
        remote.command("pause");       // paused by hand during the call: stays so
        remote.command("resume");
        QTest::qWait(300);
        QVERIFY(!music.playing());
    }
    void tellsOfChangesAndJumpsOnly()
    {
        PlayerEngine speech, music;
        ChannelMixer mixer(&speech, &music);
        MediaRemote remote(&mixer);
        QSignalSpy changed(&remote, &MediaRemote::changed);
        mixer.setFocus("music");
        music.load(info("nd:1"), true);
        QTRY_VERIFY(music.playing());
        QTest::qWait(600);
        QVERIFY(changed.size() >= 1);
        changed.clear();
        QTest::qWait(2500);
        QCOMPARE(changed.size(), 0);   // plays on: nothing to tell
        music.seek(120);
        QTRY_VERIFY(changed.size() >= 1);
    }
    void menus()
    {
        QSettings().setValue("abs/server", m_server.url());
        QSettings().setValue("abs/username", "eve");
        fakeSecrets().insert("abs/" + m_server.url() + "|eve", "t");
        World w;
        w.abs.login(m_server.url(), "eve", "x");
        QVERIFY(w.rows("nonsense").isEmpty());
        QCOMPARE(titles(w.rows("music")), QStringList({"Liked songs", "Playlists", "Albums"}));
        const QVariantList albums = w.rows("albums");
        QCOMPARE(titles(albums), QStringList({"Album"}));
        const QVariantList songs = w.rows(albums[0].toMap().value("id").toString());
        QCOMPARE(titles(songs), QStringList({"Song 1", "Song 2"}));

        QSignalSpy list(&w.tree, &MediaTree::playList), item(&w.tree, &MediaTree::playItem);
        w.tree.play(songs[1].toMap().value("id").toString());   // the second one, with the album around it
        QTRY_COMPARE(list.size(), 1);
        QCOMPARE(list[0][0].toList().size(), 2);
        QCOMPARE(list[0][1].toInt(), 1);
        w.tree.search("song");
        QTRY_COMPARE(list.size(), 2);

        m_server.setUp(false);
        bool worked = true;
        w.rows(albums[0].toMap().value("id").toString(), &worked);
        QVERIFY(!worked);   // the car says so, instead of showing an empty album
    }
    void booksAndPodcasts()
    {
        World w;
        const auto answer = m_server.answer;
        m_server.answer = [answer](const FakeServer::Request &r) {
            return r.path == "/login" ? answer({"POST", "/api/authorize", {}, {}}) : answer(r);
        };
        w.abs.login(m_server.url(), "eve", "x");
        QTRY_VERIFY(w.abs.loggedIn());
        const QVariantList libs = w.rows("books");   // waits for the libraries
        QCOMPARE(titles(libs), QStringList({"Books", "Casts"}));
        const QVariantList books = w.rows(libs[0].toMap().value("id").toString());
        QCOMPARE(titles(books), QStringList({"Alpha"}));   // not the one without audio
        QCOMPARE(books[0].toMap().value("progress").toDouble(), 0.5);
        const QVariantList casts = w.rows(libs[1].toMap().value("id").toString());
        QVERIFY(!casts[0].toMap().value("playable").toBool());
        const QVariantList episodes = w.rows(casts[0].toMap().value("id").toString());
        QCOMPARE(titles(episodes), QStringList({"New", "Old"}));
        QCOMPARE(titles(w.rows("continue")), QStringList({"Alpha", "Old"}));

        QSignalSpy item(&w.tree, &MediaTree::playItem);
        w.tree.play(episodes[1].toMap().value("id").toString());
        QCOMPARE(item.size(), 1);
        QCOMPARE(item[0][0].toString(), QString("p1"));
        QCOMPARE(item[0][1].toString(), QString("e1"));
    }
};

QTEST_MAIN(RemoteTest)
#include "test_remote.moc"
