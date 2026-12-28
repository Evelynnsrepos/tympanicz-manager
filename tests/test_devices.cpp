// Tests for OtherDevices: a computer and a phone (both in this process) with a small stand-in for the sync server's
// relay between them. The real relay has its own tests in server/tests.
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QtEndian>

#include "FakeSecrets.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "app/MediaRemote.h"
#include "app/OtherDevices.h"
#include "player/ChannelMixer.h"
#include "player/PlaybackQueue.h"
#include "player/PlayerEngine.h"

namespace {
QString wav() { return QDir::temp().filePath("tympanicz-devices.wav"); }
QVariantMap info(const QString &id)
{
    return {{"itemId", id}, {"episodeId", ""}, {"title", "T" + id}, {"author", "A"}, {"cover", "https://music/?token=secret"}, {"duration", 200.0},
            {"tracks", QVariantList{QVariantMap{{"url", QUrl::fromLocalFile(wav())}, {"startOffset", 0}, {"duration", 200.0}}}}};
}

// Plays the part of the server and of the device on the other side: keeps this device's wait open until the test
// answers it, and remembers what this device sends.
class Server : public QTcpServer
{
public:
    QPointer<QTcpSocket> waiting;
    QJsonObject ask, state;          // the last wait, and everything published
    QJsonArray commands;             // sent by this device
    QByteArray published;            // raw
    int publishes = 0, waitStatus = 0, commandStatus = 204;

    Server()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, this, [this, s] { read(s); });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
    }
    void tell(const QJsonObject &answer)
    {
        QVERIFY(QTest::qWaitFor([this] { return !waiting.isNull(); }));
        send(std::exchange(waiting, nullptr), 200, answer);
    }

private:
    static void send(QTcpSocket *s, int status, const QJsonObject &body)
    {
        const QByteArray data = status == 204 ? QByteArray() : QJsonDocument(body).toJson();
        s->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Length: " + QByteArray::number(data.size()) + "\r\nConnection: close\r\n\r\n" + data);
        s->disconnectFromHost();
    }
    void read(QTcpSocket *s)
    {
        const QByteArray all = s->property("got").toByteArray() + s->readAll();
        s->setProperty("got", all);
        const qsizetype end = all.indexOf("\r\n\r\n");
        qsizetype length = 0;
        for (const QByteArray &line : all.left(end).toLower().split('\n'))
            if (line.startsWith("content-length:"))
                length = line.mid(15).trimmed().toLongLong();
        if (end < 0 || all.size() < end + 4 + length)
            return;
        const QByteArray raw = all.mid(end + 4), path = all.split(' ').value(1);
        const QJsonObject body = QJsonDocument::fromJson(raw).object();
        if (path.endsWith("/devices/wait")) {
            ask = body;
            if (waitStatus)
                return send(s, waitStatus, {});
            waiting = s;
        } else if (path.endsWith("/devices/state")) {
            ++publishes;
            published = raw;
            const QJsonObject news = body["state"].toObject();
            for (auto it = news.begin(); it != news.end(); ++it)
                state.insert(it.key(), it.value());
            send(s, 204, {});
        } else if (path.endsWith("/devices/command")) {
            commands.append(body);
            send(s, commandStatus, {});
        } else {
            send(s, 200, {{"docs", QJsonArray{}}, {"username", "eve"}, {"token", "t"}, {"accountId", "a"}});
        }
    }
};

struct World {
    Server server;
    Profile profile;
    SyncClient sync{&profile};
    PlayerEngine speech, music;
    ChannelMixer mixer{&speech, &music};
    PlaybackQueue sq{"queue"}, mq{"musicQueue"};
    MediaRemote remote{&mixer};
    OtherDevices devices{&sync, &remote, &mixer, &sq, &mq};
    World() { sync.signIn(QString("http://127.0.0.1:%1").arg(server.serverPort()), "eve", "long password"); }
    void play(const QString &id) { mixer.route(info(id))->load(info(id)); }
};
}

class DevicesTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-test");
        QCoreApplication::setApplicationName("devices");
        QFile f(wav());
        QVERIFY(f.open(QIODevice::WriteOnly));
        const quint32 bytes = 200 * 16000, rate = 8000;
        QByteArray head = QByteArray("RIFF").append(4, '\0').append("WAVEfmt ");
        const auto u32 = [&](quint32 v) { v = qToLittleEndian(v); head.append(reinterpret_cast<const char *>(&v), 4); };
        const auto u16 = [&](quint16 v) { v = qToLittleEndian(v); head.append(reinterpret_cast<const char *>(&v), 2); };
        u32(16); u16(1); u16(1); u32(rate); u32(rate * 2); u16(2); u16(16);
        head.append("data"); u32(bytes);
        qToLittleEndian(quint32(head.size() - 8 + bytes), head.data() + 4);
        f.write(head);
        f.resize(head.size() + bytes);
    }
    void init() { QSettings().clear(); fakeSecrets().clear(); }

    void isControlled()
    {
        World w;
        w.mq.setList({QVariantMap{{"itemId", "nd:1"}, {"title", "One"}, {"cover", "secret"}}, QVariantMap{{"itemId", "nd:2"}}, QVariantMap{{"itemId", "nd:3"}}}, 0);
        w.play("nd:1");
        w.server.tell({{"seq", 5}, {"fresh", true}});
        QTRY_COMPARE(w.server.publishes, 1);
        QCOMPARE(w.server.state["title"].toString(), QString("Tnd:1"));
        QCOMPARE(w.server.state["queue"].toArray().size(), 3);
        QVERIFY(!w.server.published.contains("secret"));   // links of covers carry logins
        QTRY_COMPARE(w.server.ask["ack"].toInt(), 5);
        QCOMPARE(w.server.ask["watch"].toBool(), false);

        // Only what changed goes out.
        w.music.setVolume(0.25);
        QTRY_COMPARE(w.server.state["volume"].toDouble(), 0.25);
        QVERIFY(!w.server.state.contains("books"));
        w.devices.tellBooks();                                               // a chapter was made here
        QTRY_VERIFY(w.server.state["books"].toDouble() > 0);
        QVERIFY(!w.server.published.contains("queue\""));

        QSignalSpy jump(&w.devices, &OtherDevices::jumpAsked), item(&w.devices, &OtherDevices::playAsked), take(&w.devices, &OtherDevices::takeAsked);
        QTRY_VERIFY(w.music.playing());
        w.server.tell({{"seq", 6}, {"commands", QJsonArray{
            QJsonObject{{"do", "pause"}}, QJsonObject{{"do", "volume"}, {"arg", 7}}, QJsonObject{{"do", "seek"}, {"arg", 50}},
            QJsonObject{{"do", "jump"}, {"arg", QJsonObject{{"by", 2}, {"itemId", "nd:3"}, {"episodeId", ""}}}},
            QJsonObject{{"do", "jump"}, {"arg", QJsonObject{{"by", 1}, {"itemId", "nd:3"}, {"episodeId", ""}}}},   // the queue moved on meanwhile
            QJsonObject{{"do", "jump"}, {"arg", QJsonObject{{"by", 1}, {"itemId", "nd:9"}, {"episodeId", ""}}}},   // not in it any more
            QJsonObject{{"do", "item"}, {"arg", QJsonObject{{"itemId", "b1"}, {"episodeId", "e"}}}},
            QJsonObject{{"do", "take"}, {"arg", QJsonObject{{"itemId", "nd:7"}, {"music", true}, {"position", 12.0}}}},
            QJsonObject{{"do", "deleteAllData"}}}}});
        QTRY_COMPARE(take.size(), 1);
        QCOMPARE(take[0][0].toString(), QString("music"));
        QVERIFY(!w.music.playing());
        QCOMPARE(w.music.volume(), 1.0);
        QTRY_COMPARE(w.music.position(), 50.0);
        QCOMPARE(jump.size(), 2);
        QCOMPARE(jump[0][0].toInt(), 2);
        QCOMPARE(jump[1][0].toInt(), 2);
        QCOMPARE(item[0][0].toString(), QString("b1"));
        QTRY_COMPARE(w.server.state["focusedPlaying"].toBool(), false);

        // Turned off: it neither listens nor tells.
        QTRY_VERIFY(w.server.waiting);
        w.devices.setAllowed(false);
        QTRY_VERIFY(w.server.waiting.isNull());
        const int before = w.server.publishes;
        w.music.setVolume(0.5);
        QTest::qWait(200);
        QCOMPARE(w.server.publishes, before);
        QVERIFY(w.server.waiting.isNull());
    }

    void controls()
    {
        World w;
        w.devices.setAllowed(false);   // a phone that only controls
        w.devices.setWatching(true);
        const QJsonArray queue{QJsonObject{{"itemId", "nd:1"}, {"title", "One"}}, QJsonObject{{"itemId", "nd:2"}, {"title", "Two"}}};
        const QJsonObject playing{{"loaded", true}, {"playing", true}, {"focusedPlaying", true}, {"music", true}, {"itemId", "nd:1"}, {"title", "One"},
                                  {"position", 10.0}, {"duration", 100.0}, {"rate", 1.0}, {"volume", 0.5}, {"queue", queue}, {"queueIndex", 0}};
        QTRY_VERIFY(w.server.ask["watch"].toBool());
        w.server.tell({{"seq", 5}, {"online", QJsonArray{"pc", "tab"}}, {"devices", QJsonArray{
            QJsonObject{{"id", "pc"}, {"name", "desk"}, {"age", 2000}, {"state", playing}},
            QJsonObject{{"id", "tab"}, {"name", "tablet"}, {"state", QJsonObject{{"loaded", false}}}}}}});
        QTRY_COMPARE(w.devices.devices().size(), 2);
        QCOMPARE(w.devices.current()["name"].toString(), QString("desk"));   // the one that plays
        QVERIFY(w.devices.position() >= 12 && w.devices.position() < 14);    // counted on from there
        QCOMPARE(w.devices.queue().size(), 2);
        QCOMPARE(w.server.publishes, 0);

        // Shown at once, and sent in order; a drag sends only its newest value after the first.
        w.devices.send("pause");
        QCOMPARE(w.devices.current()["focusedPlaying"].toBool(), false);
        for (double v : {0.6, 0.7, 0.8, 0.9})
            w.devices.send("volume", v);
        w.devices.jump(1);
        QTRY_COMPARE(w.server.commands.size(), 3);
        QCOMPARE(w.server.commands.at(0)["command"]["do"].toString(), QString("pause"));
        QCOMPARE(w.server.commands.at(0)["to"].toString(), QString("pc"));
        QCOMPARE(w.server.commands.at(1)["command"]["arg"].toDouble(), 0.9);
        QCOMPARE(w.server.commands.at(2)["command"]["arg"]["itemId"].toString(), QString("nd:2"));
        QCOMPARE(w.server.commands.at(2)["command"]["arg"]["by"].toInt(), 1);

        // Its answer to an earlier value doesn't pull the slider back.
        QSignalSpy books(&w.devices, &OtherDevices::booksChanged);
        w.server.tell({{"seq", 6}, {"online", QJsonArray{"pc", "tab"}}, {"devices", QJsonArray{
            QJsonObject{{"id", "pc"}, {"name", "desk"}, {"state", QJsonObject{{"volume", 0.6}, {"books", 7.0}, {"title", "Two"}, {"position", 0.0}}}}}}});
        QTRY_COMPARE(w.devices.current()["title"].toString(), QString("Two"));
        QCOMPARE(w.devices.current()["volume"].toDouble(), 0.9);
        QCOMPARE(w.devices.queue().size(), 2);   // not sent again, still known
        QCOMPARE(books.size(), 1);

        QSignalSpy take(&w.devices, &OtherDevices::takeAsked);
        w.devices.playHere();
        QCOMPARE(take.size(), 1);
        QCOMPARE(take[0][1].toMap()["items"].toList().size(), 2);
        QTRY_COMPARE(w.server.commands.size(), 4);

        // The other way: this one stops only once the other has it.
        w.play("nd:5");
        QTRY_VERIFY(w.music.playing());
        w.server.commandStatus = 410;
        QSignalSpy said(&w.devices, &OtherDevices::said);
        w.devices.playThere();
        QTRY_COMPARE(said.size(), 1);
        QVERIFY(w.music.playing());
        w.server.commandStatus = 204;
        w.devices.playThere();
        QTRY_VERIFY(!w.music.playing());
        QCOMPARE(w.server.commands.at(w.server.commands.size() - 1)["command"]["arg"]["itemId"].toString(), QString("nd:5"));

        // It goes away; a book made on this device can't be sent anywhere.
        w.server.tell({{"seq", 7}, {"online", QJsonArray{"tab"}}});
        QTRY_COMPARE(w.devices.current()["name"].toString(), QString("tablet"));
        QVERIFY(!OtherDevices::movable("tts_1"));
        w.devices.setWatching(false);
        QVERIFY(w.devices.devices().isEmpty());
    }

    void oldServer()
    {
        World w;
        w.server.waitStatus = 404;
        w.devices.setWatching(true);
        QTRY_VERIFY(w.devices.outdated());
        QVERIFY(!w.devices.connected());
    }
};

QTEST_MAIN(DevicesTest)
#include "test_devices.moc"
