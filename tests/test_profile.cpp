// Unit tests for Profile: stable id, export contents (settings + data JSON, no secrets), wipe.
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <QTest>

#include "account/Profile.h"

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
