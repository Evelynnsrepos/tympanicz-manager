// Unit tests for adding dropped files: the audiobook / ebook / music guess, names on the server, and the uploads to
// Audiobookshelf and tympanicz-fetch (FakeServer), with real little WAV files.
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "adding/FileAdder.h"
#include "sources/FetchClient.h"

using FileSorter::File;

namespace {
File song(const QString &path, const QString &album = {}, const QString &artist = {}, double seconds = 200, bool folder = false, const QString &genre = {})
{
    return {path, folder, {}, artist, album, genre, seconds};
}

void write(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

// JSON with single quotes: moc stumbles over raw strings here.
QByteArray json(const char *text) { return QByteArray(text).replace('\'', '"'); }

QByteArray wav()
{
    const quint32 rate = 8000, bytes = rate * 2;
    const auto le = [](quint32 v, int n) { QByteArray b; for (int i = 0; i < n; ++i) b.append(char(v >> (8 * i))); return b; };
    return "RIFF" + le(36 + bytes, 4) + "WAVEfmt " + le(16, 4) + le(1, 2) + le(1, 2) + le(rate, 4) + le(rate * 2, 4) + le(2, 2) + le(16, 2)
        + "data" + le(bytes, 4) + QByteArray(bytes, '\0');
}
}

class AddingTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("adding");
        QSettings().clear();
    }
    void guessesTheKind()
    {
        const auto kind = [](const QList<File> &f) { return FileSorter::sort(f).value(0).kind; };
        QCOMPARE(kind({song("/a/x.m4b")}), QString("audiobook"));
        QCOMPARE(kind({song("/a/x.mp3", "A", "B", 200)}), QString("music"));
        QCOMPARE(kind({song("/a/x.mp3", "A", "B", 2000)}), QString("audiobook"));
        QCOMPARE(kind({song("/a/x.mp3", "A", "B", 200, false, "Hörbuch")}), QString("audiobook"));
        QCOMPARE(kind({song("/a/x.pdf")}), QString("ebook"));
        QCOMPARE(kind({song("/Audiobooks/x/1.mp3", {}, {}, 200, true)}), QString("audiobook"));
        QList<File> chapters, songs;
        for (int i = 0; i < 80; ++i) {
            chapters.append(song(QString("/d/%1.mp3").arg(i), "Long book", "Author", 300));
            songs.append(song(QString("/d/%1.mp3").arg(i), {}, QString("Artist %1").arg(i % 9), 240));
        }
        QCOMPARE(kind(chapters), QString("audiobook"));
        QCOMPARE(kind(songs), QString("music"));
    }
    void groupsWhatBelongsTogether()
    {
        const auto groups = FileSorter::sort({
            song("/in/Book/CD 1/01.mp3", {}, {}, 1200, true), song("/in/Book/CD 2/01.mp3", {}, {}, 1200, true),
            song("/in/Book/cover.jpg", {}, {}, 0, true), song("/in/Book/book.pdf", {}, {}, 0, true),
            song("/down/a.mp3", "One", "X"), song("/down/b.mp3", "Two", "Y"), song("/down/My_paper.pdf"),
            song("/down/c.m4b"), song("/down/d.m4b")});
        QCOMPARE(groups.size(), 6);
        const auto book = std::find_if(groups.begin(), groups.end(), [](const auto &g) { return g.title == "Book"; });
        QVERIFY(book != groups.end());
        QCOMPARE(book->files.size(), 2);
        QCOMPARE(book->extras, QStringList({"/in/Book/cover.jpg", "/in/Book/book.pdf"}));
        QCOMPARE(groups.last().title, QString("My paper"));   // loose files next to it stay apart
        QCOMPARE(FileSorter::uploadNames({"/in/Book/CD 1/01.mp3", "/in/Book/CD 2/01.mp3", "/x/01.mp3", "/y/01.MP3"}),
                 QStringList({"CD01 01.mp3", "CD02 01.mp3", "01.mp3", "01 (2).MP3"}));
    }
    void sendsEachToItsServer()
    {
        QTemporaryDir dir;
        const QString in = dir.path() + "/in";
        write(in + "/Audiobook/CD1/01.wav", wav());
        write(in + "/Audiobook/CD2/01.wav", wav());
        write(in + "/Audiobook/cover.jpg", "jpg");
        write(in + "/Songs/a \"b\".wav", wav());
        write(in + "/Songs/c.wav", wav());
        write(in + "/notes.txt", "x");
        write(dir.path() + "/Paper.pdf", "%PDF");

        FakeServer shelf, music;
        QByteArray book, paper;
        bool exists = true, oldMusic = true;
        shelf.answer = [&](const FakeServer::Request &r) -> FakeServer::Reply {
            if (r.path == "/login")
                return {200, json("{'user':{'id':'u','username':'eve','token':'tok'}}")};
            if (r.path.startsWith("/api/libraries"))
                return {200, json("{'libraries':[{'id':'pod','mediaType':'podcast'},"
                    "{'id':'b1','name':'Audio','mediaType':'book','settings':{'audiobooksOnly':true},'folders':[{'id':'f1','fullPath':'/audio'}]},"
                    "{'id':'b2','name':'Ebooks','mediaType':'book','folders':[{'id':'f2','fullPath':'/ebooks'}]}]}")};
            if (r.path == "/api/filesystem/pathexists")
                return {200, exists && r.body.contains("Paper") ? json("{'exists':true}") : json("{'exists':false}")};
            if (r.path == "/api/upload")
                (r.body.contains("Paper") ? paper : book) = r.body;
            return {};
        };
        QStringList songs;
        music.answer = [&](const FakeServer::Request &r) -> FakeServer::Reply {
            if (!r.path.startsWith("/upload"))
                return {};
            if (oldMusic)
                return {404, json("{'error':'not found'}")};
            if (r.verb == "POST") {
                songs << QUrl::fromPercentEncoding(r.path.mid(13));
                if (songs.size() == 2)
                    return {507, json("{'error':'disk is full'}")};
                if (r.body != wav())
                    return {400, json("{'error':'damaged'}")};
            }
            return {};
        };
        AbsClient abs;
        FetchClient fetch;
        FileAdder adder(&abs, &fetch);
        const auto row = [&](const QString &title) {
            for (int i = 0; i < adder.count(); ++i)
                if (adder.data(adder.index(i), FileAdder::TitleRole) == title)
                    return i;
            return -1;
        };
        const auto get = [&](const QString &title, int role) { return adder.data(adder.index(row(title)), role).toString(); };

        adder.drop({QUrl::fromLocalFile(in + "/notes.txt")});
        QVERIFY(!adder.status().isEmpty() && adder.count() == 0);
        adder.drop({QUrl::fromLocalFile(in), QUrl::fromLocalFile(dir.path() + "/Paper.pdf")});
        QTRY_COMPARE_WITH_TIMEOUT(adder.count(), 3, 20000);
        QCOMPARE(get("Audiobook", FileAdder::KindRole), QString("audiobook"));
        QCOMPARE(get("Songs", FileAdder::KindRole), QString("music"));
        QCOMPARE(get("Paper", FileAdder::KindRole), QString("ebook"));
        QVERIFY(!adder.canStart());   // nothing is connected

        abs.login(shelf.url(), "eve", "pw");
        fetch.configure(music.url(), "token");
        QTRY_VERIFY(adder.booksReady() && adder.musicReady() && adder.canStart());
        QCOMPARE(adder.audiobookLibrary(), QString("b1"));
        QCOMPARE(adder.ebookLibrary(), QString("b2"));
        adder.setAuthor(row("Audiobook"), "A / Writer");

        QSignalSpy finished(&adder, &FileAdder::finished);
        adder.start();
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished[0], QVariantList({1, 2}));
        QCOMPARE(get("Audiobook", FileAdder::StateRole), QString("done"));
        QVERIFY(get("Songs", FileAdder::ErrorRole).contains("install.sh"));
        QVERIFY(get("Paper", FileAdder::ErrorRole).contains("already"));
        QCOMPARE(shelf.count("POST /api/upload"), 1);   // the whole book at once
        for (const char *part : {"\r\n\r\nb1\r\n", "\r\n\r\nf1\r\n", "\r\n\r\nA Writer\r\n", "\"CD01 01.wav\"", "\"CD02 01.wav\"", "\"cover.jpg\""})
            QVERIFY2(book.contains(part), part);

        exists = oldMusic = false;   // both can go now, and only what is left goes
        adder.start();
        QTRY_COMPARE(finished.count(), 2);
        QCOMPARE(finished[1], QVariantList({1, 1}));
        QVERIFY(paper.contains("\r\n\r\nb2\r\n") && paper.contains("%PDF"));
        QCOMPARE(get("Songs", FileAdder::ErrorRole), QString("disk is full"));
        QTRY_COMPARE(music.count("POST /scan"), 1);       // one song did arrive
        adder.start();
        QTRY_COMPARE(finished.count(), 3);
        QCOMPARE(songs, QStringList({"a \"b\".wav", "c.wav", "c.wav"}));   // goes on where it stopped
        QCOMPARE(shelf.count("POST /api/upload"), 2);
        QVERIFY(!adder.canStart());
        adder.closed();
        QCOMPARE(adder.count(), 0);
    }
    void stoppingAndClosing()
    {
        QTemporaryDir dir;
        write(dir.path() + "/One.pdf", "1");
        write(dir.path() + "/Two.pdf", "2");
        FakeServer shelf;
        shelf.answer = [&](const FakeServer::Request &r) -> FakeServer::Reply {
            if (r.path == "/login")
                return {200, json("{'user':{'id':'u','username':'eve','token':'tok'}}")};
            if (r.path.startsWith("/api/libraries"))
                return {200, json("{'libraries':[{'id':'b','mediaType':'book','folders':[{'id':'f','fullPath':'/a'}]}]}")};
            return {};
        };
        AbsClient abs;
        FetchClient fetch;
        abs.login(shelf.url(), "eve", "pw");
        FileAdder adder(&abs, &fetch);
        QTRY_VERIFY(adder.booksReady());
        adder.drop({QUrl::fromLocalFile(dir.path() + "/One.pdf"), QUrl::fromLocalFile(dir.path() + "/Two.pdf")});
        QTRY_COMPARE(adder.count(), 2);
        QSignalSpy finished(&adder, &FileAdder::finished);
        adder.start();
        QVERIFY(adder.sending());
        adder.closed();                // uploads go on without the sheet
        QCOMPARE(adder.count(), 2);
        adder.remove(0);               // stopped while it is sent: the next one takes over
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished[0], QVariantList({1, 0}));
        QCOMPARE(shelf.count("POST /api/upload"), 1);
        QCOMPARE(adder.data(adder.index(0), FileAdder::TitleRole).toString(), QString("Two"));
    }
};

QTEST_MAIN(AddingTest)
#include "test_adding.moc"
