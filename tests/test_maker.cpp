// Tests for AudiobookMaker with a stand-in r4u: a book that is made again survives being stopped and goes on where it
// was, presets reach r4u, a failed chapter says why. And for MakeWorker: a pause that was set in Read4U reaches the device that asked, its Resume lifts it, and
// presets from there are checked.
#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "core/Device.h"
#include "downloads/DownloadManager.h"
#include "ebook/AudiobookMaker.h"
#include "ebook/EbookReader.h"
#include "ebook/Read4USetup.h"
#include "ebook/ShelfUploader.h"
#include "making/JobDocs.h"
#include "making/MakeWorker.h"
#include "media/MediaStore.h"

#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

// 22050 Hz, one second for each line. It hangs at a line with the word that is in the file "hang", waits while there is a
// file "paused" next to it, and writes down what it was called with and what it read.
const char kR4u[] = R"sh(#!/bin/sh
d="$(dirname "$0")"
[ "$1" = info ] || echo "$*" >> "$d/args"
case "$1" in
info) printf '{"version":"0.3.0","engines":[],"voices":[{"label":"mine","engine":"kokoro","preset":""},{"label":"slow","engine":"voxcpm","preset":""}],"builtin":["kokoro:a"],"presets":{"en":["kokoro:a"],"de":["pocket:b"]},"gpu_limit":100,"book_presets":[{"name":"fast","quality":"fast","voices":{"en":"mine","de":"slow"},"own":false},{"name":"heavy","quality":"best","voices":{"en":"slow","de":"slow"},"own":true}],"books_paused":%s,"profiles":{"en":{"studio":"mine"},"de":{"studio":"slow"}}}' "$([ -f "$d/paused" ] && echo true || echo false)"; exit;;
books) rm "$d/paused"; exit;;
synth) ;;
*) exit;;
esac
[ -f "$d/broken" ] && { cat "$d/broken" >&2; exit 1; }
while [ -f "$d/paused" ]; do sleep 0.1; done
printf 'RIFF....WAVEfmt \020\000\000\000\001\000\001\000\042\126\000\000\104\254\000\000\002\000\020\000data....'
while read -r line; do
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
        for (const char *f : {"args", "heard", "hang", "paused", "broken"})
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
