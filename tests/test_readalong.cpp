// Tests for the read-along text: the .lrc files (SpokenText), the ones added to older books (MadeBook), and
// ReadAlong following a player through a book made here, one on a fake Audiobookshelf and one downloaded from it.
#include <QDir>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QtEndian>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "downloads/DownloadManager.h"
#include "downloads/MadeBook.h"
#include "lyrics/Lyrics.h"
#include "lyrics/ReadAlong.h"
#include "lyrics/SpokenText.h"
#include "media/MediaStore.h"
#include "player/PlayerEngine.h"

class ReadAlongTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;
    QByteArray m_item, m_text = "[00:00.00] Zero.\n[00:02.00] Two.\n";
    int m_textStatus = 200;

    static QByteArray wav()   // 3 s of silence: 8 kHz, 16-bit, mono
    {
        QByteArray w("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\x40\x1f\0\0\x80\x3e\0\0\2\0\x10\0data\0\0\0\0", 44);
        qToLittleEndian<quint32>(48036, w.data() + 4);
        qToLittleEndian<quint32>(48000, w.data() + 40);
        return w + QByteArray(48000, 0);
    }
    static void write(const QString &path, const QByteArray &data)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(data) == data.size());
    }
    static QString read(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }
    struct App
    {
        AbsClient abs;
        MediaStore store;
        DownloadManager downloads{&abs, &store};
        PlayerEngine player;
        ReadAlong text{&abs, &downloads, &player};
    };
    // A book of two chapters made on this device.
    static void make(const QString &folder)
    {
        MadeBook::Text t;
        t.engine = "read4u";
        t.add("One", {"First sentence.", "", "Second sentence."});
        t.add("Two", {"Third sentence."});
        const MadeBook book(folder);
        QVERIFY(book.create({{"itemId", "tts_x"}, {"title", "X"}}, t));
        write(folder + "/001 One.wav", wav());
        write(folder + "/002 Two.wav", wav());
        QVERIFY(book.addChapter(1, "002 Two.wav", 3) && book.addChapter(0, "001 One.wav", 3));
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("readalong");
        // Two chapters; the second one's text isn't there.
        m_item = R"({"id":"b","mediaType":"book","media":{"duration":6,"metadata":{"title":"B"},"tracks":[
            {"startOffset":0,"duration":3,"contentUrl":"/a/1","metadata":{"relPath":"001 - A.wav","ext":".wav"}},
            {"startOffset":3,"duration":3,"contentUrl":"/a/2","metadata":{"relPath":"002 - B.wav","ext":".wav"}}]},
            "libraryFiles":[{"ino":"77","metadata":{"relPath":"001 - A.lrc"}},{"ino":"78","metadata":{"relPath":"cover.jpg"}}]})";
        m_server.answer = [this](const FakeServer::Request &r) -> FakeServer::Reply {
            const QByteArray path = r.path.split('?').first();
            if (path == "/login" || path == "/api/authorize")
                return {200, R"({"user":{"username":"eve","accessToken":"t"}})"};
            if (path == "/api/items/b")
                return {200, m_item};
            if (path == "/api/items/b/file/77")
                return m_textStatus == 200 ? FakeServer::ranged(r, m_text) : FakeServer::Reply{m_textStatus, ""};
            if (path.startsWith("/a/"))
                return FakeServer::ranged(r, wav());
            return {path.endsWith("/cover") ? 404 : 200, "{}"};
        };
    }
    void init()
    {
        QSettings().clear();
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
        m_textStatus = 200;
    }

    void timesFromRead4U()
    {
        const auto lines = SpokenText::fromRead4U("  5%|##\r 9%\n{\"at\": 0.75, \"text\": \"One\"}\nwarning {x}\n{\"at\": 61.5, \"text\": \"H\\u00e9 [1:23] left.\"}\n{\"at\": 2");
        QCOMPARE(lines.size(), 2);
        QTemporaryDir d;
        const QString audio = d.filePath("003 Mr. X.m4a");
        QVERIFY(SpokenText::save(audio, lines, false));
        const QString lrc = read(d.filePath("003 Mr. X.lrc"));
        QCOMPARE(lrc, QString::fromUtf8("[00:00.75] One\n[01:01.50] Hé [1:23] left.\n"));
        const QVariantList back = Lyrics::parseLrc(lrc);   // a time in the text is text
        QCOMPARE(back.size(), 2);
        QCOMPARE(back[1].toMap().value("text").toString(), QString::fromUtf8("Hé [1:23] left."));
        QVERIFY(SpokenText::fromRead4U("old r4u says nothing").isEmpty());
    }
    void estimates()
    {
        // Ten characters a second, with Read4U's pauses.
        const auto lines = SpokenText::estimate({QString(47, 'a'), "", QString(50, 'b')}, 10 + 0.75 + 1.6 + 2 + 3 * 0.4, "One");
        QCOMPARE(lines.size(), 2);
        QCOMPARE(qRound(lines[0].at * 100), 265);
        QCOMPARE(qRound(lines[1].at * 100), 815);
        QCOMPARE(SpokenText::estimate({"ab", "cd"}, 4)[1].at, 2.0);   // no narrator: no pauses
        QVERIFY(SpokenText::estimate({}, 4).isEmpty());
    }
    void followsABookMadeHere()
    {
        App a;
        const QString home = a.downloads.rootPath() + "/tts_x";
        make(home);
        a.downloads.scan();
        a.player.load(a.downloads.localInfo("tts_x"), false);
        QVERIFY(a.text.available());   // made before there was text: it was added
        QVERIFY(read(home + "/001 One.lrc").startsWith("[re:estimated]\n["));
        QVERIFY(a.text.estimated());
        QCOMPARE(a.text.lines(), QStringList({"First sentence.", "Second sentence."}));
        a.player.seek(5);
        QTRY_COMPARE(a.text.lines(), QStringList{"Third sentence."});
        QTRY_COMPARE(a.text.current(), 0);
        a.player.seek(0);
        QTRY_COMPARE(a.text.lines().size(), 2);
        a.text.seek(1);
        QTRY_COMPARE(a.text.current(), 1);
        a.player.unload();
        QVERIFY(!a.text.available() && a.text.lines().isEmpty() && a.text.current() == -1);
    }
    void followsABookOnTheServer()
    {
        App a;
        a.abs.login(m_server.url(), "eve", "pw");
        QTRY_VERIFY(a.abs.loggedIn());
        QVariantList tracks, chapters;
        for (int i = 0; i < 2; ++i) {
            tracks.append(QVariantMap{{"url", m_server.url() + "/a/" + QString::number(i + 1)}, {"startOffset", i * 3.0}, {"duration", 3.0}});
            chapters.append(QVariantMap{{"title", "c"}, {"start", i * 3.0}, {"end", i * 3.0 + 3}});
        }
        m_textStatus = 500;   // trouble at first: it is not asked for on every tick
        a.player.load({{"itemId", "b"}, {"duration", 6.0}, {"tracks", tracks}, {"chapters", chapters}}, true);
        QTRY_VERIFY(a.text.available());
        QTRY_VERIFY(a.player.position() > 0.8);
        QCOMPARE(m_server.count("GET /api/items/b/file/77"), 1);
        QVERIFY(!a.text.loading() && a.text.lines().isEmpty());
        a.player.unload();
        m_textStatus = 200;
        a.player.load({{"itemId", "b"}, {"duration", 6.0}, {"tracks", tracks}, {"chapters", chapters}}, false);
        QTRY_COMPARE(a.text.lines(), QStringList({"Zero.", "Two."}));
        QVERIFY(!a.text.estimated());
        QSignalSpy moved(&a.text, &ReadAlong::currentChanged);
        a.text.seek(1);
        QTRY_COMPARE(a.text.current(), 1);
        a.player.seek(4);   // a chapter without text
        QTRY_VERIFY(a.text.lines().isEmpty());
        QCOMPARE(a.text.current(), -1);
        QVERIFY(a.text.available());
    }
    void downloadsTheTextToo()
    {
        App a;
        a.abs.login(m_server.url(), "eve", "pw");
        QTRY_VERIFY(a.abs.loggedIn());
        a.downloads.download("b", {}, "B");
        QTRY_VERIFY(a.downloads.isDownloaded("b"));
        QCOMPARE(read(a.downloads.rootPath() + "/b/track_000.lrc"), QString::fromUtf8(m_text));
        QVERIFY(!QFile::exists(a.downloads.rootPath() + "/b/track_001.lrc"));
        m_server.setUp(false);
        a.player.load(a.downloads.localInfo("b"), false);
        QCOMPARE(a.text.lines(), QStringList({"Zero.", "Two."}));
        a.player.unload();
        m_server.setUp(true);

        a.downloads.remove("b");   // the text failing must not cost the audio
        m_textStatus = 404;
        a.downloads.download("b", {}, "B");
        QTRY_VERIFY(a.downloads.isDownloaded("b"));
    }
};

QTEST_MAIN(ReadAlongTest)
#include "test_readalong.moc"
