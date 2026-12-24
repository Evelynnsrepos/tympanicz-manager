// Unit tests for mixed playlists: list edits and files (MixPlaylists), the Spotify data shapes
// (PlaylistFile), song matching (SongMatch), and an import against fake servers (MixImporter).
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryFile>
#include <QTest>
#include <QUrlQuery>

#include "FakeSecrets.h"
#include "library/MixImporter.h"
#include "library/MixPlaylists.h"
#include "library/PlaylistFile.h"
#include "sources/NavidromeSource.h"
#include "sources/SongMatch.h"
#include "sources/YouTubeSource.h"

namespace {
QVariantMap song(const QString &id, const QString &title, const QString &author = {}, double duration = 0)
{
    return {{"itemId", id}, {"title", title}, {"author", author}, {"duration", duration}};
}
QStringList ids(const MixPlaylists &m, const QString &mix)
{
    QStringList out;
    for (const QVariant &v : m.songs(mix))
        out << v.toMap().value("itemId").toString();
    return out;
}
}

class MixesTest : public QObject
{
    Q_OBJECT
    QTcpServer m_server;   // plays both the music server (/rest/) and the Invidious instance (/api/)
    bool m_libraryUp = true;
    int m_searches = 0;    // Invidious searches

    QByteArray answer(const QUrl &url)
    {
        const QString q = QUrlQuery(url).queryItemValue(url.path().startsWith("/api") ? "q" : "query", QUrl::FullyDecoded);
        if (url.path().startsWith("/rest/")) {
            if (!m_libraryUp)
                return R"({"subsonic-response":{"status":"failed","error":{"message":"down"}}})";
            const QByteArray hit = q.contains("joga") ? R"([{"id":"7","title":"Jóga","artist":"Björk","album":"Homogenic","duration":305}])" : "[]";
            return R"({"subsonic-response":{"status":"ok","searchResult3":{"song":)" + hit + "}}}";
        }
        ++m_searches;
        return q.contains("fog & horn") || q.contains("fog and horn")
            ? R"j([{"type":"video","videoId":"abc","title":"Kei Arada - Fog & Horn (Official Video)","author":"Kei Arada","lengthSeconds":200}])j" : "[]";
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-test");
        QCoreApplication::setApplicationName("mixes");
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = m_server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] {
                const QByteArray body = answer(QUrl(QString::fromUtf8(s->readAll().split(' ').value(1))));
                s->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                s->disconnectFromHost();
            });
        });
        QVERIFY(m_server.listen(QHostAddress::LocalHost));
    }
    void init()
    {
        QSettings().clear();
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/mixes").removeRecursively();
        m_libraryUp = true;
        m_searches = 0;
    }

    void editsAndKeeps()
    {
        MixPlaylists m;
        QVariantMap withCover = song("nd:1", "One");
        withCover.insert("cover", "http://server/cover?t=secret");
        const QString id = m.create("Road trip", {withCover});
        QVERIFY(m.add(id, song("yt:a", "Two")));
        QVERIFY(!m.add(id, song("yt:a", "Two")));                       // no doubles
        QVERIFY(!m.add(id, song("li_book", "A book")));                 // songs only
        QVERIFY(!m.add(id, song("spotify:track:1", "Not from here")));
        QVERIFY(m.add(id, song("nd:3", "Three")));
        m.move(id, 2, 0);
        QCOMPARE(ids(m, id), QStringList({"nd:3", "nd:1", "yt:a"}));
        m.removeAt(id, 1);
        QVERIFY(m.add(id, song("nd:1", "One"), 1));                     // Undo puts it back in its place
        m.rename(id, "  ");
        m.rename(id, "Night drive");

        MixPlaylists again;   // from the file
        QCOMPARE(ids(again, id), QStringList({"nd:3", "nd:1", "yt:a"}));
        QCOMPARE(again.playlists().first().toMap().value("name").toString(), QString("Night drive"));
        QFile f(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/mixes/" + id + ".json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!f.readAll().contains("secret"));   // cover links hold the login token

        const QVariantMap gone = again.remove(id);
        QVERIFY(MixPlaylists().playlists().isEmpty());
        again.restore(gone);
        QCOMPARE(ids(MixPlaylists(), id).size(), 3);
    }

    void readsSpotifyData()
    {
        const QVariantList zip = PlaylistFile::fromJson(R"({"playlists":[{"name":"Mix","items":[
            {"track":{"trackName":"Joga","artistName":"Björk","albumName":"Homogenic"},"episode":null},
            {"track":null,"episode":{"episodeName":"A podcast"}}]},{"name":"Empty","items":[]}]})");
        QCOMPARE(zip.size(), 1);
        QCOMPARE(zip.first().toMap().value("songs").toList().size(), 1);
        const QVariantList liked = PlaylistFile::fromJson(R"({"tracks":[{"artist":"X","album":"Y","track":"Z"}],"albums":[]})");
        QCOMPARE(liked.first().toMap().value("songs").toList().first().toMap().value("title").toString(), QString("Z"));
        const QVariantList script = PlaylistFile::fromJson(R"({"format":"tympanicz-import/1","playlists":[
            {"name":"S","tracks":[{"title":"T","artists":["A","B"],"album":"","durationMs":61000}]}]})");
        const QVariantMap t = script.first().toMap().value("songs").toList().first().toMap();
        QCOMPARE(t.value("author").toString(), QString("A, B"));
        QCOMPARE(t.value("duration").toDouble(), 61.0);
        QVERIFY(PlaylistFile::fromJson("not json").isEmpty());
    }

    void matches()
    {
        const auto lib = [](const QVariantMap &want, const QVariantList &found) { return SongMatch::fromLibrary(want, found).value("itemId").toString(); };
        const auto yt = [](const QVariantMap &want, const QVariantList &found) { return SongMatch::fromYouTube(want, found).value("itemId").toString(); };
        QCOMPARE(SongMatch::plain("Jóga (feat. Someone) - Remastered 2011"), QString("joga"));
        const QVariantMap home = song("", "Home", "The Fog");
        QCOMPARE(lib(home, {song("nd:1", "Home Again", "The Fog"), song("nd:2", "Home", "Other"), song("nd:3", "Home (Live)", "The Fog"),
                            song("nd:4", "Home - 2009 Remaster", "Fog")}), QString("nd:4"));
        QCOMPARE(lib(song("", "Home - Live at Wembley", "The Fog"), {song("nd:4", "Home", "The Fog"), song("nd:3", "Home (Live)", "The Fog")}), QString("nd:3"));
        QCOMPARE(lib(song("", "Home", "The Fog", 200), {song("nd:5", "Home", "The Fog", 400)}), QString());
        QCOMPARE(yt(home, {song("yt:cover", "The Fog - Home (Cover)", "Some Kid"), song("yt:loop", "The Fog - Home", "Loops", 3600),
                           song("yt:other", "Home", "Somebody"), song("yt:video", "The Fog - Home (Official Video)", "Label"),
                           song("yt:song", "Home", "The Fog", 200)}), QString("yt:song"));
        QCOMPARE(yt(home, {song("yt:x", "Homeward", "The Fog")}), QString());
        QCOMPARE(lib(song("", "さくら", "森山"), {song("nd:9", "さくら", "森山")}), QString("nd:9"));
    }

    void imports()
    {
        const QString base = "http://127.0.0.1:" + QString::number(m_server.serverPort());
        QSettings().setValue("navidrome/url", base);
        QSettings().setValue("navidrome/user", "u");
        QSettings().setValue("navidrome/salt", "s");
        QSettings().setValue("navidrome/token", "t");
        QSettings().setValue("youtube/instance", base);
        NavidromeSource navidrome;
        YouTubeSource youtube;
        MixPlaylists mixes;
        MixImporter import(&mixes, &navidrome, &youtube);

        QTemporaryFile file;
        QVERIFY(file.open());
        const QByteArray items = R"([{"track":{"trackName":"Jóga","artistName":"Björk","albumName":"Homogenic"}},
            {"track":{"trackName":"Fog & Horn","artistName":"Kei Arada","albumName":""}},
            {"track":{"trackName":"Nowhere","artistName":"Nobody","albumName":""}}])";
        file.write(R"({"playlists":[{"name":"One","items":)" + items + R"(},{"name":"Two","items":)" + items + "}]}");
        file.close();
        import.open(QUrl::fromLocalFile(file.fileName()));
        QCOMPARE(import.playlists().size(), 2);

        m_libraryUp = false;   // the library is down: nothing may be filled with YouTube copies
        import.add(0);
        QTRY_VERIFY(!import.busy());
        QCOMPARE(m_searches, 0);
        const QString one = mixes.playlists().first().toMap().value("id").toString();
        QCOMPARE(mixes.playlists().first().toMap().value("wanted").toInt(), 3);

        m_libraryUp = true;
        import.find(one);
        import.addAll();   // only "Two" is left
        QCOMPARE(mixes.playlists().size(), 2);
        QTRY_VERIFY_WITH_TIMEOUT(!import.busy(), 10000);
        const QString two = mixes.playlists().last().toMap().value("id").toString();
        for (const QString &mix : {one, two})
            QCOMPARE(ids(mixes, mix), QStringList({"nd:7", "yt:abc", "want:Nobody|Nowhere"}));
        QCOMPARE(mixes.songs(one).at(1).toMap().value("title").toString(), QString("Fog & Horn"));   // not the video title
        QCOMPARE(m_searches, 3);   // the found one was not searched again for "Two"
        QCOMPARE(ids(MixPlaylists(), two).first(), QString("nd:7"));   // saved
    }

    void failedLookupsAnswer()
    {
        YouTubeSource youtube;   // no instance set
        NavidromeSource navidrome;   // not signed in
        int answers = 0;
        const auto count = [&answers](const QVariantMap &info) { answers += info.isEmpty(); };
        youtube.resolve("yt:abc", count);
        navidrome.resolve("nd:1", count);
        QCOMPARE(answers, 2);   // the queue waits for these to go on to the next song
    }
};

QTEST_GUILESS_MAIN(MixesTest)
#include "test_mixes.moc"
