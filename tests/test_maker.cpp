// Tests for AudiobookMaker with a stand-in r4u: a book that is made again survives being stopped and goes on where it
// was, presets reach r4u, a failed chapter says why. And for MakeWorker: a pause that was set in Read4U reaches the device that asked, its Resume lifts it, and
// presets from there are checked. Also the book folder, progress inside a chapter, and chapters going to Audiobookshelf.
#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "core/Device.h"
#include "downloads/DownloadManager.h"
#include "ebook/AudiobookMaker.h"
#include "ebook/BookFolder.h"
#include "ebook/EbookReader.h"
#include "ebook/Read4USetup.h"
#include "ebook/ShelfUploader.h"
#include "making/JobDocs.h"
#include "making/SharedBooks.h"
#include "making/MakeWorker.h"
#include "media/MediaStore.h"

#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

// 22050 Hz, one second for each line. It hangs at a line with the word that is in the file "hang", waits while there is a
// file "paused" next to it, says when each line starts if there is a file "timed", and writes down what it was called with and what it read.
const char kR4u[] = R"sh(#!/bin/sh
d="$(dirname "$0")"
[ "$1" = info ] || echo "$*" >> "$d/args"
case "$1" in
info) printf '{"version":"0.3.0","engines":[],"voices":[{"label":"mine","engine":"kokoro","preset":""},{"label":"slow","engine":"voxcpm","preset":""}],"builtin":["kokoro:a"],"presets":{"en":["kokoro:a"],"de":["pocket:b"]},"gpu_limit":100,"book_presets":[{"name":"fast","quality":"fast","voices":{"en":"mine","de":"slow"},"own":false},{"name":"heavy","quality":"best","voices":{"en":"slow","de":"slow"},"own":true}],"books_paused":%s,"profiles":{"en":{"studio":"mine"},"de":{"studio":"slow"}}}' "$([ -f "$d/paused" ] && echo true || echo false)"; exit;;
books) rm "$d/paused"; exit;;
extract) printf '{"title":"The Tale","lang":"en","chapters":[{"title":"One","sentences":["This is One."]},{"title":"Two","sentences":["This is Two."]}]}'; exit;;
synth) ;;
*) exit;;
esac
[ -f "$d/broken" ] && { cat "$d/broken" >&2; exit 1; }
while [ -f "$d/paused" ]; do sleep 0.1; done
printf 'RIFF....WAVEfmt \020\000\000\000\001\000\001\000\042\126\000\000\104\254\000\000\002\000\020\000data....'
at=0
while read -r line; do
    [ -f "$d/timed" ] && printf '{"at":%s,"text":"%s"}\n' "$at" "$line" >&2; at=$((at+1))
    echo "$line" >> "$d/heard"
    [ -f "$d/hang" ] && case "$line" in *"$(cat "$d/hang")"*) exec sleep 60;; esac
    head -c 44100 /dev/zero
done
)sh";

class TestMaker : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    FakeServer m_server;

    struct App {
        AbsClient abs;
        MediaStore store;
        DownloadManager downloads{&abs, &store};
        EbookReader reader{&abs};
        Read4USetup r4u;
        AudiobookMaker maker{&abs, &reader, &downloads, &r4u};
    };

    QString path(const char *name) const { return m_dir.filePath(name); }
    void put(const char *name, const QByteArray &text)
    {
        QFile f(path(name));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(text) == text.size());
    }
    QString said(const char *name) const
    {
        QFile f(path(name));
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }

private slots:
    void initTestCase()
    {
#ifdef Q_OS_WIN
        QSKIP("the stand-in is a shell script");
#endif
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("maker");
        put("r4u", kR4u);
        QFile(path("r4u")).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        m_server.answer = [](const FakeServer::Request &r) -> FakeServer::Reply {
            if (r.path.startsWith("/api/v1/"))
                return {200, "{\"docs\":[]}"};
            if (r.path == "/api/authorize")
                return {200, "{\"user\":{\"username\":\"eve\",\"token\":\"t\"}}"};
            return {200, "{\"libraries\":[]}"};
        };
    }
    void init()
    {
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
        QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
        for (const char *f : {"args", "heard", "hang", "paused", "broken", "timed"})
            QFile::remove(path(f));
        QSettings s;
        s.clear();
        s.setValue("audiobookMaker/r4uPath", path("r4u"));
        s.setValue("audiobookMaker/engine", "read4u");
    }

    void madeAgainGoesOn()
    {
        QByteArray book;
        for (const char *n : {"One", "Two", "Three"})
            book += QByteArray("Chapter ") + n + "\n\nThis is " + n + " " + QByteArray("and it goes on ").repeated(110) + ".\n\n";
        put("Tale.txt", book);
        const auto file = QUrl::fromLocalFile(path("Tale.txt"));
        QString id;
        {
            App a;
            a.maker.makeFromFile(file);
            QTRY_VERIFY_WITH_TIMEOUT(!a.maker.busy(), 20000);
            id = a.downloads.property("downloads").toList().value(0).toMap().value("itemId").toString();
            a.maker.makeMore(id, 1);
            QTRY_VERIFY_WITH_TIMEOUT(!a.maker.busy(), 20000);
            QVERIFY(!said("args").contains("--preset"));

            a.r4u.refresh();
            QTRY_VERIFY(a.r4u.ready());
            QCOMPARE(a.r4u.choices(), QStringList({"preset:fast", "mine"}));   // the engine of "slow" isn't here
            a.maker.setBookVoice("preset:fast");
            a.maker.setPlaceOf([](const QString &) { return 1e6; });           // the listener is in chapter two
            put("hang", "is Two");
            QFile::remove(path("heard"));
            a.maker.makeFromFile(file);
            QTRY_VERIFY_WITH_TIMEOUT(said("heard").contains("is Two"), 20000);
            QVERIFY(a.maker.keeps());
            a.maker.cancel();
            const QVariantMap old = MadeBook(a.downloads.rootPath() + '/' + id).meta();
            QCOMPARE(old.value("remake").toInt(), 2);
            QCOMPARE(old.value("tracks").toList().size(), 2);                  // still plays
            QVERIFY(MadeBook(a.downloads.rootPath() + '/' + id).patch({{"shelf", QVariantMap{{"title", "Tale"}, {"files", QStringList{"x"}}}}}));
        }
        QVERIFY(said("args").contains("--preset fast"));
        QFile::remove(path("hang"));
        QFile::remove(path("heard"));
        App a;                                                                 // after a restart
        const MadeBook made(a.downloads.rootPath() + '/' + id);
        const QString work = a.downloads.rootPath() + "/.making-" + id;
        QVERIFY(QFile::exists(work));
        a.maker.goOn(id);
        QTRY_VERIFY_WITH_TIMEOUT(!a.maker.busy(), 20000);
        QVERIFY(!said("heard").contains("is One") && said("heard").contains("is Two"));
        QCOMPARE(made.meta().value("remake").toInt(), 0);
        QCOMPARE(made.meta().value("voice").toString(), QString("preset:fast"));
        QCOMPARE(made.meta().value("tracks").toList().size(), 2);
        QCOMPARE(made.meta().value("shelf").toMap().value("title").toString(), QString("Tale"));
        QVERIFY(!made.meta().value("shelf").toMap().contains("files"));        // every file goes up again
        QVERIFY(!QFile::exists(work) && !QFile::exists(work + "-old"));

        put("hang", "is One");
        a.maker.makeFromFile(file);
        QTRY_VERIFY_WITH_TIMEOUT(said("heard").contains("is One"), 20000);
        a.maker.pause(id);
        QVERIFY(QFile::exists(work));
        a.maker.dropRemake(id);
        QVERIFY(!QFile::exists(work));
        QCOMPARE(made.meta().value("remake").toInt(), 0);
        QCOMPARE(made.meta().value("tracks").toList().size(), 2);

        a.maker.makeFromFile(file);
        QTRY_VERIFY(QFile::exists(work));
        a.downloads.remove(id, {});                                            // the book, and what was to replace it
        QVERIFY(!a.maker.busy() && !QFile::exists(work));
    }

    // A chapter that fails says why, and can be made after that.
    void failedChapter()
    {
        App a;
        const QString id = "tts_f";
        MadeBook::Text text;
        text.engine = "read4u";
        text.add("One", {"This is One."});
        text.add("Two", {"This is Two."});
        QVERIFY(MadeBook(a.downloads.rootPath() + '/' + id).create({{"itemId", id}, {"title", "Tale"}}, text));
        put("broken", "out of memory");
        a.maker.makeChapter(id, 1);
        QTRY_VERIFY_WITH_TIMEOUT(!a.maker.busy(), 20000);
        QVERIFY(a.maker.problems().value(id).toString().contains("out of memory"));
        QFile::remove(path("broken"));
        a.maker.goOn(id);
        QVERIFY(a.maker.problems().isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(!a.maker.busy(), 20000);
        QCOMPARE(a.maker.chapters(id).value(1).toMap().value("state").toString(), QString("made"));
        QCOMPARE(a.maker.chapters(id).value(0).toMap().value("state").toString(), QString());
    }

    void fromTheBookFolder()
    {
        QVERIFY(QDir(m_dir.path()).mkpath("books/Author"));
        put("books/Author/Tale.epub", "PK\3\4 not a real one");
        put("books/Notes.txt", "Hello there.");
        put("books/cover.jpg", "x");
        App a;
        {
            BookFolder folder(&a.downloads);
            QVERIFY(folder.books().isEmpty());
            folder.choose(QUrl::fromLocalFile(path("books")));
        }
        BookFolder folder(&a.downloads);                                       // after a restart
        QCOMPARE(folder.books().size(), 2);
        const QVariantMap tale = folder.books().value(1).toMap();
        QCOMPARE(tale.value("title").toString(), QString("Tale"));
        QCOMPARE(tale.value("format").toString(), QString("epub"));
        a.maker.makeFromFile(QUrl(tale.value("file").toString()), true);
        QTRY_COMPARE(folder.books().size(), 1);                                // it is under the made ones now
        QCOMPARE(a.downloads.downloads().value(0).toMap().value("title").toString(), QString("The Tale"));
        put("books/New.pdf", "%PDF-");
        QTRY_COMPARE(folder.books().size(), 2);
        a.downloads.remove(a.downloads.downloads().value(0).toMap().value("itemId").toString(), {});
        QTRY_COMPARE(folder.books().size(), 3);
    }

    void progressInsideAChapter()
    {
        put("timed", "");
        put("hang", "seven");
        QByteArray text = "Chapter One\n\n";
        for (const char *n : {"one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"})
            text += QByteArray("Here comes sentence number ") + n + ". ";
        put("Tale.txt", text);
        App a;
        a.maker.makeFromFile(QUrl::fromLocalFile(path("Tale.txt")));
        QTRY_VERIFY_WITH_TIMEOUT(a.maker.chapterProgress() > 0.4 && a.maker.chapterProgress() < 0.7, 10000);
        QCOMPARE(a.maker.progress(), a.maker.chapterProgress());               // the only chapter
        a.maker.cancel();
        QCOMPARE(a.maker.progress(), 0.0);
    }

    void chaptersGoToTheServer()
    {
        const auto before = m_server.answer;
        const auto back = qScopeGuard([&] { m_server.answer = before; });
        m_server.answer = [before](const FakeServer::Request &r) -> FakeServer::Reply {
            if (r.path == "/api/libraries")
                return {200, "{\"libraries\":[{\"id\":\"e\",\"name\":\"Ebooks\",\"mediaType\":\"book\"},{\"id\":\"a\",\"name\":\"Audiobooks\",\"mediaType\":\"book\"}]}"};
            if (r.path == "/api/me")
                return {200, "{\"type\":\"admin\",\"permissions\":{\"upload\":true}}"};
            return before(r);
        };
        QSettings s;
        s.setValue("abs/server", m_server.url());
        s.setValue("abs/username", "eve");
        SecretStore::write("abs:" + m_server.url() + "|eve", "t");
        App a;
        ShelfUploader shelf(&a.abs, &a.downloads);
        a.abs.restoreSession();
        QTRY_COMPARE(shelf.library(), QString("a"));                           // not the ebooks, though they come first
        MadeBook::Text text;
        text.engine = "read4u";
        text.add("One", {"This is One."});
        text.add("Two", {"This is Two."});
        const MadeBook book(a.downloads.rootPath() + "/tts_e");
        QVERIFY(book.create({{"itemId", "tts_e"}, {"title", "Tale"}, {"firstPart", 1},
                             {"shelf", QVariantMap{{"server", m_server.url()}, {"library", "a"}, {"title", "Tale"}, {"serverId", "li"}}}}, text));
        QFile file(a.downloads.rootPath() + "/tts_e/1.m4a");
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write("x") == 1);
        file.close();
        QVERIFY(book.addChapter(0, "1.m4a", 1));
        a.downloads.scan();
        QSignalSpy grown(&shelf, &ShelfUploader::grown);
        m_server.log.clear();
        shelf.sync("tts_e");
        QTRY_COMPARE(grown.size(), 1);
        QVERIFY(m_server.log.contains("POST /api/upload"));
        QVERIFY(m_server.log.indexOf("POST /api/items/li/scan") > m_server.log.indexOf("POST /api/upload"));
        shelf.sync("tts_e");                                                   // nothing new
        QTest::qWait(200);
        QCOMPARE(grown.size(), 1);
    }

    // Two devices in one: what this one tells is read back as if it came from another, and the wishes the other way.
    void booksOnAllDevices()
    {
        QSettings s;
        s.setValue("sync/server", m_server.url());
        s.setValue("sync/username", "eve");
        SecretStore::write("sync:" + m_server.url() + "|eve", "t");
        App a;
        Profile profile;
        SyncClient sync(&profile);
        ShelfUploader shelf(&a.abs, &a.downloads);
        MakeWorker worker(&sync, &a.abs, &a.maker, &a.downloads, &shelf, &a.r4u);
        QTemporaryDir books;
        QFile file(books.filePath("Fog.txt"));
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write("Chapter 1\n\nFog came in.\n") > 0);
        file.close();
        BookFolder folder(&a.downloads);
        folder.choose(QUrl::fromLocalFile(books.path()));
        MadeBook::Text text;
        text.engine = "read4u";
        for (const char *t : {"One", "Two", "Three", "Four"})
            text.add(t, {QString("This is %1.").arg(t)});
        const MadeBook book(a.downloads.rootPath() + "/tts_e");
        QVERIFY(book.create({{"itemId", "tts_e"}, {"title", "Tale"}, {"shelf", QVariantMap{{"serverId", "li"}, {"files", QStringList{"1.m4a"}}}}}, text));
        a.downloads.scan();
        SharedBooks shared(&sync, &a.maker, &a.downloads, &folder, &shelf, &a.r4u, &worker);
        QTRY_COMPARE(JobDocs::ids(JobDocs::Made).size(), 1);
        const QString key = JobDocs::ids(JobDocs::Made).first();
        const auto state = [&](int c) { return JobDocs::read(JobDocs::Made, key).value("chapters").toList().value(c).toMap().value("state").toString(); };
        QCOMPARE(shared.book("tts_e").value("count").toInt(), 4);
        QVERIFY(shared.book("tts_e").value("here").toBool());
        QVERIFY(shared.books().isEmpty());                                      // only those of the others
        QVERIFY(!QJsonDocument(QJsonObject::fromVariantMap(JobDocs::read(JobDocs::Folder, Device::id()))).toJson().contains("/"));   // not where they are

        // From the other device.
        const auto wish = [&](const char *id, QVariantMap w) {
            w.insert({{"device", Device::id()}, {"by", "phone"}, {"at", QDateTime::currentMSecsSinceEpoch()}});
            JobDocs::write(JobDocs::Wish, id, w);
            emit sync.synced();
        };
        wish("1", {{"book", "tts_e"}, {"what", "make"}, {"chapter", 2}});
        QCOMPARE(JobDocs::ids(JobDocs::Wish).size(), 1);                        // not turned on: nothing happens
        QVERIFY(!a.maker.busy());
        worker.setEnabled(true);
        QTRY_COMPARE_WITH_TIMEOUT(state(2), QString("made"), 20000);
        QCOMPARE(state(0), QString());
        QVERIFY(JobDocs::ids(JobDocs::Wish).isEmpty());
        for (const QVariantMap &bad : {QVariantMap{{"book", "../x"}, {"what", "all"}}, QVariantMap{{"book", "tts_e"}, {"what", "make"}, {"chapter", 9}},
                                       QVariantMap{{"book", "tts_e"}, {"what", "from"}, {"chapter", -1}}, QVariantMap{{"book", "tts_e"}, {"what", "delete"}},
                                       QVariantMap{{"book", "/etc/passwd"}, {"what", "book"}}}) {
            wish("bad", bad);
            QVERIFY(JobDocs::ids(JobDocs::Wish).isEmpty() && !a.maker.busy());
        }
        wish("2", {{"book", "tts_e"}, {"what", "all"}});
        QTRY_COMPARE_WITH_TIMEOUT(JobDocs::read(JobDocs::Made, key).value("partial").toBool() || state(0) != "made" || state(1) != "made", false, 20000);
        const QVariantMap file0 = JobDocs::read(JobDocs::Folder, Device::id()).value("books").toList().value(0).toMap();
        QCOMPARE(file0.value("title").toString(), QString("Fog"));
        wish("3", {{"book", file0.value("id")}, {"what", "book"}});
        QTRY_COMPARE_WITH_TIMEOUT(JobDocs::ids(JobDocs::Made).size(), 2, 20000);

        // Now this device is the one that asks.
        const auto other = [&](const char *second, int files) {
            JobDocs::write(JobDocs::Made, "pc.x", {{"device", "pc"}, {"name", "Desk"}, {"id", "tts_file_x"}, {"serverId", "lx"}, {"title", "Far"}, {"files", files}, {"partial", true}, {"next", files}, {"whole", 90},
                {"chapters", QVariantList{QVariantMap{{"title", "A"}, {"state", "made"}}, QVariantMap{{"title", "B"}, {"state", second}}, QVariantMap{{"title", "C"}, {"state", ""}}}}});
            emit sync.synced();
        };
        QSignalSpy grown(&shared, &SharedBooks::grown);
        other("", 1);
        QCOMPARE(shared.books().size(), 1);
        QVERIFY(!shared.books()[0].toMap().value("takes").toBool());
        shared.needNow("lx");
        QVERIFY(JobDocs::ids(JobDocs::Wish).isEmpty());                         // that computer doesn't do it
        JobDocs::write(JobDocs::Maker, "pc", {{"name", "Desk"}, {"at", QDateTime::currentMSecsSinceEpoch()}});
        emit sync.synced();
        shared.needNow("lx");
        shared.needNow("lx");
        QCOMPARE(JobDocs::ids(JobDocs::Wish).size(), 1);
        const QVariantMap asked = JobDocs::read(JobDocs::Wish, JobDocs::ids(JobDocs::Wish).first());
        QCOMPARE(asked.value("device").toString() + asked.value("book").toString() + asked.value("chapter").toString(), QString("pctts_file_x1"));
        QCOMPARE(shared.book("lx").value("chapters").toList()[1].toMap().value("state").toString(), QString("asked"));
        QCOMPARE(grown.size(), 0);
        other("made", 2);
        QCOMPARE(grown.size(), 1);
        QCOMPARE(shared.growing("lx").value("files").toInt(), 2);
        QCOMPARE(shared.growing("lx").value("done").toBool(), false);
        a.downloads.remove("tts_e");
        QTRY_VERIFY(!JobDocs::ids(JobDocs::Made).contains(key));
    }

    void forAnotherDevice()
    {
        QSettings s;
        s.setValue("sync/server", m_server.url());
        s.setValue("sync/username", "eve");
        s.setValue("abs/server", m_server.url());
        s.setValue("abs/username", "eve");
        s.setValue("making/forOthers", true);
        SecretStore::write("sync:" + m_server.url() + "|eve", "t");
        SecretStore::write("abs:" + m_server.url() + "|eve", "t");
        App a;
        Profile profile;
        SyncClient sync(&profile);
        ShelfUploader shelf(&a.abs, &a.downloads);
        shelf.setEnabled(true);
        MakeWorker worker(&sync, &a.abs, &a.maker, &a.downloads, &shelf, &a.r4u);
        a.abs.restoreSession();
        sync.syncNow();
        QTRY_VERIFY(a.abs.loggedIn() && sync.lastSyncAt() > 0 && a.r4u.ready());
        const auto state = [] { return JobDocs::read(JobDocs::State, "j"); };

        // Presets: only what Read4U here offers.
        const QVariantMap hello = JobDocs::read(JobDocs::Maker, Device::id());
        QCOMPARE(hello.value("presets").toList().size(), 2);
        QCOMPARE(hello.value("de").toStringList(), QStringList({"mine", "slow", "pocket:b"}));
        const QVariantMap good{{"maker", Device::id()}, {"name", "Night"}, {"quality", "fast"}, {"en", "kokoro:a"}, {"de", ""}};
        QVariantMap voice = good, name = good, quality = good, other = good;
        voice["en"] = "/etc/passwd";
        name["name"] = "--remove";
        quality["quality"] = "x";
        other["maker"] = "another";
        for (const QVariantMap &p : {voice, name, quality, other, good, QVariantMap{{"maker", Device::id()}, {"name", "fast"}, {"remove", true}},
                                     QVariantMap{{"maker", Device::id()}, {"name", "heavy"}, {"remove", true}}}) {
            JobDocs::write(JobDocs::Preset, "p", p);
            emit sync.synced();
            QCOMPARE(JobDocs::ids(JobDocs::Preset).size(), p == other ? 1 : 0);
        }
        QTRY_VERIFY(said("args").contains("--remove"));
        QCOMPARE(said("args"), QString("preset Night --voice kokoro:a --lang en --quality fast\npreset Night --voice studio --lang de\npreset heavy --remove\n"));

        // Books are paused in Read4U.
        MadeBook::Text text;
        text.engine = "read4u";
        text.add("One", {"This is One."});
        QVERIFY(MadeBook(a.downloads.rootPath() + "/tts_e").create({{"itemId", "tts_e"}, {"title", "Tale"}}, text));
        put("paused", "");
        JobDocs::write(JobDocs::Job, "j", {{"itemId", "e"}, {"title", "Tale"}, {"format", "epub"}, {"where", "pc"}, {"maker", Device::id()}, {"go", ""}});
        emit sync.synced();
        QCOMPARE(state().value("state").toString(), QString("making"));
        QTRY_VERIFY(!a.r4u.busy());
        a.r4u.refresh();                                                       // the maker does this after a silence
        QTRY_VERIFY(a.maker.waits());
        emit sync.synced();
        QCOMPARE(state().value("state").toString(), QString("paused"));
        QVERIFY(state().value("here").toBool());
        emit sync.synced();
        QVERIFY(QFile::exists(path("paused")));
        QVariantMap wish = JobDocs::read(JobDocs::Job, "j");
        wish["go"] = "1";                                                      // Resume on the phone
        JobDocs::write(JobDocs::Job, "j", wish);
        emit sync.synced();
        QCOMPARE(state().value("state").toString(), QString("making"));
        QTRY_VERIFY(!QFile::exists(path("paused")));
        QTRY_VERIFY_WITH_TIMEOUT(!MadeBook(a.downloads.rootPath() + "/tts_e").meta().value("tracks").toList().isEmpty(), 20000);
    }
};

QTEST_MAIN(TestMaker)
#include "test_maker.moc"
