// Unit tests for the account module: Profile (stable id, export, wipe), LocalDocs (allow-list,
// theme path mapping, round trip) and SyncClient::acceptableUrl (https / LAN-only http).
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "account/LocalDocs.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "core/HomeNetwork.h"

class ProfileTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("profile");
        QSettings().clear();
    }

    void idIsStable()
    {
        const QString first = Profile().id();
        QVERIFY(!first.isEmpty());
        QCOMPARE(Profile().id(), first);
    }

    void exportHasSettingsAndFiles()
    {
        QSettings().setValue("player/skipBack", 15);
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        QFile f(dir + "/progress.json");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"pending":[]})");
        f.close();

        Profile p;
        p.setName("Eve");
        const QJsonObject o = QJsonDocument::fromJson(p.exportJson()).object();
        QCOMPARE(o.value("format").toString(), QString("tympanicz-export-1"));
        QCOMPARE(o.value("profile").toObject().value("name").toString(), QString("Eve"));
        QCOMPARE(o.value("settings").toObject().value("player/skipBack").toInt(), 15);
        QVERIFY(o.value("files").toObject().contains("progress.json"));
    }

    void localDocsAllowList()
    {
        QVERIFY(LocalDocs::syncable("set/trims/abc"));
        QVERIFY(LocalDocs::syncable("theme/mine.json"));
        QVERIFY(!LocalDocs::syncable("set/abs/accounts"));
        QVERIFY(!LocalDocs::syncable("set/sync/server"));
        QVERIFY(!LocalDocs::syncable("theme/../evil.json"));
        QVERIFY(LocalDocs::syncable("mix/abc.json"));
        QVERIFY(!LocalDocs::syncable("mix/../evil.json"));
        QVERIFY(!LocalDocs::syncable("media/abc.json"));
        QVERIFY(LocalDocs::syncable("queue/music.json") && LocalDocs::syncable("set/mixer/volume/music"));
        QSettings().setValue("app/syncVolume", false);
        QVERIFY(!LocalDocs::syncable("set/mixer/volume/music") && LocalDocs::syncable("set/mixer/duck"));
        QSettings().remove("app/syncVolume");
        LocalDocs::write("set/abs/server", "https://evil", false);   // ignored
        QVERIFY(!QSettings().contains("abs/server"));
    }

    void localDocsRoundTrip()
    {
        const QString themes = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes";
        LocalDocs::write("theme/mine.json", QJsonObject{{"name", "Mine"}}, false);
        QSettings().setValue("theme/path", themes + "/mine.json");
        const auto docs = LocalDocs::collect();
        QCOMPARE(docs.value("set/theme/path").toString(), QString("@user/mine.json"));   // portable
        QCOMPARE(docs.value("theme/mine.json").toObject().value("name").toString(), QString("Mine"));
        LocalDocs::write("set/theme/path", "@user/other.json", false);
        QCOMPARE(QSettings().value("theme/path").toString(), themes + "/other.json");
        LocalDocs::write("theme/mine.json", {}, true);
        QVERIFY(LocalDocs::read("theme/mine.json").isUndefined());
        QVERIFY(LocalDocs::fingerprint(1) != LocalDocs::fingerprint("1"));
    }

    void settingsLookTheSameAfterARestart()
    {
        const QVariantMap values{{"player/skipBack", 15}, {"rate/book", 1.25}, {"cleanup/on", true},
                                 {"trims/none/", QVariantList()},
                                 {"trims/one/", QVariantList{QVariantMap{{"start", 1.5}, {"end", 3}}}}};
        QHash<QString, QString> before;
        for (auto it = values.begin(); it != values.end(); ++it) {
            QSettings().setValue(it.key(), it.value());
            before.insert(it.key(), LocalDocs::fingerprint(LocalDocs::read("set/" + it.key())));
        }
        // What a settings file gives back in a new process: another file name, so nothing is shared in memory.
        QTemporaryDir dir;
        {
            QSettings file(dir.filePath("a.ini"), QSettings::IniFormat);
            for (auto it = values.begin(); it != values.end(); ++it)
                file.setValue(it.key(), it.value());
        }
        QVERIFY(QFile::copy(dir.filePath("a.ini"), dir.filePath("b.ini")));
        const QSettings fresh(dir.filePath("b.ini"), QSettings::IniFormat);
        for (auto it = values.begin(); it != values.end(); ++it)
            QSettings().setValue(it.key(), fresh.value(it.key()));
        for (auto it = values.begin(); it != values.end(); ++it)
            QVERIFY2(LocalDocs::fingerprint(LocalDocs::read("set/" + it.key())) == before.value(it.key()), qPrintable(it.key()));
        QCOMPARE(QSettings().value("rate/book").toDouble(), 1.25);
    }

    void urlRules()
    {
        QVERIFY(SyncClient::acceptableUrl("https://sync.example.com"));
        QVERIFY(SyncClient::acceptableUrl("http://192.168.1.5:8787"));
        QVERIFY(SyncClient::acceptableUrl("http://localhost:8787"));
        QVERIFY(SyncClient::acceptableUrl("http://nas:8787"));
        QVERIFY(!SyncClient::acceptableUrl("http://sync.example.com"));
        QVERIFY(!SyncClient::acceptableUrl("http://8.8.8.8"));
        QVERIFY(!SyncClient::acceptableUrl("ftp://nas"));
        QCOMPARE(HomeNetwork::withScheme("192.168.178.60:13378"), QString("http://192.168.178.60:13378"));
        QCOMPARE(HomeNetwork::withScheme("abs.example.com/audiobookshelf"), QString("https://abs.example.com/audiobookshelf"));
        QCOMPARE(HomeNetwork::withScheme("http://abs.example.com"), QString("http://abs.example.com"));
        QCOMPARE(HomeNetwork::withScheme("Http://nas:80/Path"), QString("http://nas:80/Path"));
        QCOMPARE(HomeNetwork::withScheme("100.101.2.3:4533"), QString("http://100.101.2.3:4533"));   // Tailscale
        QCOMPARE(HomeNetwork::withScheme("[fd00::1]:4533"), QString("http://[fd00::1]:4533"));
        QCOMPARE(HomeNetwork::withScheme("server.tail1234.ts.net"), QString("https://server.tail1234.ts.net"));
        QVERIFY(!SyncClient::acceptableUrl("http://100.200.1.1"));
    }

    void wipeRemovesEverything()
    {
        Profile p;
        const QString oldId = p.id();
        p.wipe();
        QVERIFY(QSettings().allKeys().isEmpty());
        QVERIFY(!QFile::exists(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/progress.json"));
        QVERIFY(Profile().id() != oldId);   // a fresh profile after the wipe
    }
};

QTEST_MAIN(ProfileTest)
#include "test_profile.moc"
