// Tests for having an audiobook made on another device (MakeRequests, BookTags): when the server steps in for a
// computer that is off, that it is always announced, and that Stop reaches it. One fake server plays both the
// sync server and Audiobookshelf; the computer is played by the documents it would write.
#include <QDir>
#include <QJsonArray>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "making/BookTags.h"
#include "making/JobDocs.h"
#include "making/MakeRequests.h"

class MakingTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;
    QStringList m_tags;
    bool m_syncUp = true, m_absUp = true;

    static qint64 now() { return QDateTime::currentMSecsSinceEpoch(); }
    static void computer(qint64 age) { JobDocs::write(JobDocs::Maker, "pc", {{"name", "Desk"}, {"at", now() - age}}); }

    struct App {
        Profile profile;
        SyncClient sync{&profile};
        AbsClient abs;
        MakeRequests ask{&sync, &abs};
        QSignalSpy warned{&ask, &MakeRequests::warned};
        double place = 0;
        App()
        {
            ask.setPace({3000, 800, 1000}, 50);   // silent, answer, decide
            ask.setPlaceOf([this](const QString &) { return place; });
            ask.setTarget("pc");
            abs.restoreSession();
        }
        QVariantMap job() const { return ask.jobs().value(0).toMap(); }
    };

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("making");
        m_server.answer = [this](const FakeServer::Request &r) -> FakeServer::Reply {
            if (r.path.startsWith("/api/v1/"))
                return m_syncUp ? FakeServer::Reply{200, "{\"docs\":[]}"} : FakeServer::Reply{503, "{}"};
            if (!m_absUp)
                return {503, "{}"};
            if (r.path == "/api/authorize")
                return {200, "{\"user\":{\"username\":\"eve\",\"token\":\"t\"}}"};
            if (r.path == "/api/items/e/media")
                m_tags = QJsonDocument::fromJson(r.body).object().value("tags").toVariant().toStringList();
            if (r.path.startsWith("/api/items/e"))
                return {200, QJsonDocument(QJsonObject{{"media", QJsonObject{{"tags", QJsonArray::fromStringList(m_tags)}}}}).toJson()};
            return {200, "{\"libraries\":[]}"};
        };
    }
    void init()
    {
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
        QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
        QSettings s;
        s.clear();
        s.setValue("sync/server", m_server.url());
        s.setValue("sync/username", "eve");
        s.setValue("abs/server", m_server.url());
        s.setValue("abs/username", "eve");
        SecretStore::write("sync:" + m_server.url() + "|eve", "t");
        SecretStore::write("abs:" + m_server.url() + "|eve", "t");
        m_tags = {"Fantasy"};
        m_syncUp = m_absUp = true;
    }

    void tagsLeaveOthersAlone()
    {
        const QStringList asked = BookTags::with({"a", "make-audiobook:state:failed:x"}, {true, true, "fast", "b1", 3, 9});
        QCOMPARE(asked, QStringList({"a", "make-audiobook", "make-audiobook:all", "make-audiobook:pause", "make-audiobook:voice:fast", "make-audiobook:continue:b1:3:9"}));
        QCOMPARE(BookTags::without(asked), QStringList("a"));
        QCOMPARE(BookTags::read(asked).value("state"), "asked");
        QCOMPARE(BookTags::read({"a"}).value("state"), "");
        QCOMPARE(BookTags::read({"make-audiobook:state:failed:no: text"}).value("why"), "no: text");
        const QVariantMap ready = BookTags::read({"make-audiobook", "make-audiobook:state:ready:2:4:b1:100:250"});
        QCOMPARE(ready.value("book"), "b1");
        QCOMPARE(ready.value("whole").toDouble(), 250.0);
        QCOMPARE(BookTags::read({"make-audiobook:state:making:0:4", "make-audiobook:voices:fast|slow one"}).value("voices").toStringList(), QStringList({"fast", "slow one"}));
    }

    void computerOffMeansServerWithAWarningAndStop()
    {
        computer(5000);
        App a;
        a.ask.request("e", "Tale", "epub");
        QTRY_COMPARE(a.warned.size(), 1);
        QVERIFY(a.warned[0][1].toString().contains("Desk is off"));
        QTRY_VERIFY(m_tags.contains("make-audiobook"));
        QVERIFY(m_tags.contains("Fantasy"));
        QVERIFY(!a.job().value("warning").toString().isEmpty() && a.job().value("canStop").toBool());
        m_tags << "make-audiobook:state:ready:2:4:b1:100:250";
        QTRY_COMPARE(a.job().value("book"), "b1");
        QVERIFY(!a.job().value("warning").toString().isEmpty());   // for as long as it runs
        QCOMPARE(a.ask.growing("b1").value("files").toInt(), 2);

        m_absUp = false;                                            // Stop has to arrive even if it can't right now
        a.ask.stop(a.job().value("id").toString());
        QVERIFY(a.ask.jobs().isEmpty());
        QTest::qWait(150);
        QVERIFY(m_tags.contains("make-audiobook"));
        m_absUp = true;
        QTRY_COMPARE(m_tags, QStringList("Fantasy"));
        QTRY_VERIFY(JobDocs::ids(JobDocs::Job).isEmpty());
        QCOMPARE(a.warned.size(), 1);
    }

    // A book the computer has the server make is on the phone too, and can be paused there while the computer is off.
    void jobsOfTheOtherDevices()
    {
        App a;
        JobDocs::write(JobDocs::Job, "x", {{"itemId", "e"}, {"title", "Tale"}, {"by", "pc"}, {"where", "server"}, {"asked", true}, {"at", now()}, {"since", now()}});
        m_tags << "make-audiobook" << "make-audiobook:state:ready:2:4:b1:100:250";
        QTRY_COMPARE(a.job().value("book"), "b1");
        a.ask.pause("x");
        QTRY_VERIFY(m_tags.contains("make-audiobook:pause"));
        m_tags = {"Fantasy"};                                       // the computer took them off: it is done
        QTest::qWait(200);
        QCOMPARE(a.job().value("book"), "b1");
        QVariantMap done = JobDocs::read(JobDocs::Job, "x");
        done.insert("server", QVariantMap{{"state", "done"}, {"book", "b1"}, {"made", 4}, {"count", 4}});
        JobDocs::write(JobDocs::Job, "x", done);
        QCOMPARE(a.job().value("state"), "done");
    }

    void computerOnMakesIt()
    {
        computer(0);
        App a;
        a.ask.request("e", "Tale", "epub");
        QTRY_VERIFY(!JobDocs::read(JobDocs::Job, a.job().value("id").toString()).contains("new"));
        const QString id = a.job().value("id").toString();
        QVariantMap state{{"device", "pc"}, {"state", "ready"}, {"book", "b1"}, {"made", 2}, {"files", 2}, {"count", 4},
                          {"duration", 9000}, {"whole", 20000}};
        JobDocs::write(JobDocs::State, id, state);
        QTest::qWait(3500);                                         // now it is off, but the listener has enough
        a.place = 100;
        QTest::qWait(200);
        QCOMPARE(a.warned.size(), 0);
        QCOMPARE(m_tags, QStringList("Fantasy"));
        a.place = 8000;
        QTRY_COMPARE(a.warned.size(), 1);
        QTRY_VERIFY(m_tags.contains("make-audiobook:continue:b1:2:4"));
        QCOMPARE(a.ask.growing("b1").value("files").toInt(), 2);   // still playable while the server gets ready
    }

    void aComputerThatDoesNotAnswer()
    {
        App a;
        QTimer hello;
        connect(&hello, &QTimer::timeout, this, [] { computer(0); });
        hello.start(100);
        computer(0);
        a.ask.request("e", "Tale", "epub");
        QTRY_COMPARE(a.warned.size(), 1);
        QVERIFY(a.warned[0][1].toString().contains("doesn't answer"));
        QTRY_VERIFY(m_tags.contains("make-audiobook"));             // else it arrives during the next test
    }

    void waitsWhenTheServerMayNot()
    {
        computer(5000);
        App a;
        a.ask.setServerStepsIn(false);
        a.ask.request("e", "Tale", "epub");
        QTest::qWait(1500);
        QCOMPARE(a.warned.size(), 0);
        QCOMPARE(m_tags, QStringList("Fantasy"));
        QVERIFY(a.job().value("canUseServer").toBool());
        a.ask.useServer(a.job().value("id").toString());
        QTRY_VERIFY(m_tags.contains("make-audiobook"));
        QVERIFY(a.job().value("canWait").toBool());
        a.ask.waitForComputer(a.job().value("id").toString());
        QTRY_COMPARE(m_tags, QStringList("Fantasy"));
        QTRY_COMPARE(JobDocs::ids(JobDocs::Job).size(), 1);
        QTest::qWait(600);
        QCOMPARE(m_tags, QStringList("Fantasy"));                   // waiting was their choice
    }

    void pausedIsNotOff()
    {
        JobDocs::write(JobDocs::Maker, "pc", {{"name", "Desk"}, {"at", now()}, {"voices", QStringList{"fast", "slow"}}});
        App a;
        QCOMPARE(a.ask.voices(), QStringList({"fast", "slow"}));
        a.ask.setVoice("fast");
        a.ask.request("e", "Tale", "epub");
        QTRY_VERIFY(!JobDocs::read(JobDocs::Job, a.job().value("id").toString()).contains("new"));
        const QString id = a.job().value("id").toString();
        QCOMPARE(JobDocs::read(JobDocs::Job, id).value("voice"), "fast");
        QVariantMap state{{"device", "pc"}, {"state", "making"}, {"book", "b1"}, {"made", 1}, {"files", 1}, {"count", 4},
                          {"duration", 9000}};
        a.place = 8000;                                             // needs more soon
        JobDocs::write(JobDocs::State, id, state);
        a.ask.pause(id);
        QVERIFY(a.job().value("paused").toBool());
        QVERIFY(a.job().value("text").toString().startsWith("Pausing"));
        state["state"] = "paused";
        JobDocs::write(JobDocs::State, id, state);
        QTRY_VERIFY(a.job().value("text").toString().startsWith("Paused. 1 of 4"));
        QTest::qWait(3500);                                         // off by now, but nobody is waiting for it
        QCOMPARE(a.warned.size(), 0);
        QCOMPARE(m_tags, QStringList("Fantasy"));

        a.ask.setJobVoice(id, "slow");
        QCOMPARE(JobDocs::read(JobDocs::Job, id).value("voice"), "slow");
        a.ask.resume(id);
        QVERIFY(!a.job().value("paused").toBool());
        QTRY_COMPARE(a.warned.size(), 1);                           // and now they are
        QTRY_VERIFY(m_tags.contains("make-audiobook:voice:slow") && !m_tags.contains("make-audiobook:pause"));

        a.ask.pause(id);                                            // the server
        QTRY_VERIFY(m_tags.contains("make-audiobook:pause"));
        m_tags << "make-audiobook:state:paused:1:4:b2:0:0" << "make-audiobook:voices:quick|careful";
        QTRY_VERIFY(a.job().value("text").toString().startsWith("Paused."));
        QCOMPARE(a.job().value("voices").toStringList(), QStringList({"quick", "careful"}));
        m_tags.removeAll("make-audiobook:pause");                   // the server wrote what it had read just before
        QTRY_VERIFY(m_tags.contains("make-audiobook:pause"));
        a.ask.resume(id);
        QTRY_VERIFY(m_tags.contains("make-audiobook") && !m_tags.contains("make-audiobook:pause"));
    }

    void pausedAtTheComputer()
    {
        computer(0);
        App a;
        a.ask.request("e", "Tale", "epub");
        QTRY_VERIFY(!JobDocs::read(JobDocs::Job, a.job().value("id").toString()).contains("new"));
        const QString id = a.job().value("id").toString();
        JobDocs::write(JobDocs::State, id, {{"device", "pc"}, {"state", "paused"}, {"here", true}, {"go", ""}, {"made", 1}, {"count", 4}});
        QVERIFY(a.job().value("paused").toBool());
        a.ask.resume(id);
        QVERIFY(!a.job().value("paused").toBool());
        a.ask.stop(id);
    }

    void noSyncServerNoGuessing()
    {
        computer(0);
        m_syncUp = false;
        App a;
        a.ask.request("e", "Tale", "epub");
        QTRY_COMPARE(a.warned.size(), 1);
        QVERIFY(a.warned[0][1].toString().contains("can't be reached"));
    }
};

QTEST_MAIN(MakingTest)
#include "test_making.moc"
