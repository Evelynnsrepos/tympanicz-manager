// Unit tests for the account module: Profile (stable id, export, wipe), LocalDocs (allow-list,
// theme path mapping, round trip) and SyncClient::acceptableUrl (https / LAN-only http).
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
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
