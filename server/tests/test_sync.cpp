// Tests for the sync server: invites, link, login, last-write-wins sync, export, deletion, and devices
// that watch and control each other.
// Calls the Api handlers directly on an in-memory database.
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUuid>

#include "Api.h"
#include "Store.h"

using Status = QHttpServerResponse::StatusCode;

static QJsonObject body(const QHttpServerResponse &r) { return QJsonDocument::fromJson(r.data()).object(); }
static QJsonObject doc(const QString &key, const QJsonValue &value, qint64 at)
{
    return {{"key", key}, {"value", value}, {"updatedAt", at}};
}

class SyncTest : public QObject
{
    Q_OBJECT
private slots:
    void fullFlow()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        Api api(store);
        const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const QString invite = store.createInvite();
        QJsonObject link{{"invite", invite}, {"profileId", id}, {"username", "eve"},
                         {"password", "correct horse"}, {"docs", QJsonArray{doc("theme", "glass", 100)}}};

        link["password"] = "short";
        QCOMPARE(api.link(link).statusCode(), Status::BadRequest);
        link["password"] = "correct horse";
        const QHttpServerResponse linked = api.link(link);
        QCOMPARE(linked.statusCode(), Status::Ok);
        QCOMPARE(body(linked).value("accountId").toString(), id);   // keeps the device's id
        QCOMPARE(api.link(link).statusCode(), Status::Forbidden);   // invite is used up (checked before the name, so a used/wrong invite never reveals that the name exists)

        QCOMPARE(api.login({{"username", "eve"}, {"password", "wrong password"}}).statusCode(), Status::Unauthorized);
        const QString token = body(api.login({{"username", "eve"}, {"password", "correct horse"}})).value("token").toString();
        QVERIFY(!token.isEmpty());
        QCOMPARE(api.pull("bogus", 0).statusCode(), Status::Unauthorized);

        // Older write loses, newer write wins.
        api.push(token, {{"docs", QJsonArray{doc("theme", "amoled", 50), doc("speed", 1.5, 200)}}});
        QJsonArray docs = body(api.pull(token, 0)).value("docs").toArray();
        QCOMPARE(docs.size(), 2);
        for (const QJsonValue &v : docs)
            if (v.toObject().value("key") == "theme")
                QCOMPARE(v.toObject().value("value").toString(), QString("glass"));
        api.push(token, {{"docs", QJsonArray{doc("theme", "amoled", 300)}}});
        qint64 since = 0;
        for (const QJsonValue &v : docs)
            since = qMax(since, v.toObject().value("changed").toInteger());
        docs = body(api.pull(token, since)).value("docs").toArray();
        bool sawTheme = false;
        for (const QJsonValue &v : docs)
            if (v.toObject().value("key") == "theme") {
                QCOMPARE(v.toObject().value("value").toString(), QString("amoled"));
                sawTheme = true;
            }
        QVERIFY(sawTheme);

        // A device can get a login for another one; signing one out leaves the other signed in.
        const QString second = body(api.newSession(token)).value("token").toString();
        QVERIFY(!second.isEmpty() && second != token);
        QCOMPARE(api.newSession("bogus").statusCode(), Status::Unauthorized);
        api.logout(second);
        QCOMPARE(api.pull(second, 0).statusCode(), Status::Unauthorized);
        QCOMPARE(api.pull(token, 0).statusCode(), Status::Ok);

        const QJsonObject exported = body(api.exportAll(token));
        QCOMPARE(exported.value("account").toObject().value("username").toString(), QString("eve"));
        QCOMPARE(exported.value("docs").toArray().size(), 2);

        QCOMPARE(api.deleteAccount(token, {{"password", "nope nope nope"}}).statusCode(), Status::Forbidden);
        QCOMPARE(api.deleteAccount(token, {{"password", "correct horse"}}).statusCode(), Status::NoContent);
        QCOMPARE(api.pull(token, 0).statusCode(), Status::Unauthorized);
        QVERIFY(store.docsSince(id, 0).isEmpty());
        QVERIFY(store.accountByName("eve").id.isEmpty());
    }

    void devicesControlEachOther()
    {
        Relay relay;
        QJsonObject pc, phone;   // the last answers
        const auto wait = [&](QJsonObject &into, const QString &id, bool watch, qint64 now, bool publish = true, const QString &account = "eve") {
            const qint64 seq = into.value("seq").toInteger();
            into = {};
            return relay.wait(account, {{"device", id}, {"name", id + "-name"}, {"since", seq}, {"ack", seq}, {"watch", watch}, {"publish", publish}},
                              [&into](const QJsonObject &a) { into = a; }, now);
        };
        const qint64 t = 1'000'000;
        QVERIFY(!relay.publish("eve", "pc", {{"title", "x"}}, t));   // not waiting yet
        wait(pc, "pc", false, t);
        QCOMPARE(pc.value("fresh").toBool(), true);
        QVERIFY(relay.publish("eve", "pc", {{"title", "Low Visibility"}, {"volume", 0.5}}, t));
        wait(pc, "pc", false, t);
        QVERIFY(pc.isEmpty());   // held open

        wait(phone, "phone", true, t + 2000, false);
        QCOMPARE(phone.value("online").toArray(), QJsonArray{"pc"});
        QJsonObject seen = phone.value("devices")[0].toObject();
        QCOMPARE(seen.value("name").toString(), QString("pc-name"));
        QCOMPARE(seen.value("age").toInteger(), 2000);
        QCOMPARE(seen.value("state")["title"].toString(), QString("Low Visibility"));
        wait(phone, "phone", true, t + 2000, false);
        QVERIFY(phone.isEmpty());

        // Only what changed is sent, and only to who watches.
        const QJsonObject before = pc;
        relay.publish("eve", "pc", {{"volume", 0.7}}, t + 3000);
        QCOMPARE(phone.value("devices")[0]["state"].toObject(), (QJsonObject{{"volume", 0.7}}));
        QCOMPARE(pc, before);

        // A command arrives at once, and again until the device has said that it got it.
        QVERIFY(relay.command("eve", "pc", {{"do", "pause"}}, t + 4000));
        QCOMPARE(pc.value("commands").toArray(), (QJsonArray{QJsonObject{{"do", "pause"}}}));
        const QJsonObject lost = pc;
        pc = before;
        wait(pc, "pc", false, t + 4500);
        QCOMPARE(pc.value("commands").toArray().size(), 1);
        pc = lost;
        wait(pc, "pc", false, t + 4600);
        QVERIFY(pc.isEmpty());

        // Not for another account, a device that is gone, or one that doesn't want it.
        QVERIFY(!relay.command("bob", "pc", {{"do", "play"}}, t + 5000));
        QVERIFY(!relay.command("eve", "tablet", {{"do", "play"}}, t + 5000));
        QVERIFY(!relay.command("eve", "phone", {{"do", "play"}}, t + 5000));
        QJsonObject bob;
        wait(bob, "bobs", true, t + 5000, true, "bob");
        QVERIFY(bob.value("online").toArray().isEmpty());

        // The hold ends after a while; who doesn't come back is gone, and an old command isn't kept for it.
        wait(phone, "phone", true, t + 5000, false);
        relay.tick(t + 25000);
        QVERIFY(!pc.isEmpty() && !phone.isEmpty());
        QCOMPARE(phone.value("online").toArray().size(), 1);
        wait(phone, "phone", true, t + 25000, false);
        QVERIFY(relay.command("eve", "pc", {{"do", "play"}}, t + 25500));
        relay.tick(t + 36000);
        QCOMPARE(phone.value("online").toArray().size(), 0);
        QVERIFY(!relay.command("eve", "pc", {{"do", "play"}}, t + 36000));
        wait(pc, "pc", false, t + 37000);
        QCOMPARE(pc.value("commands").toArray().size(), 0);
        QCOMPARE(pc.value("fresh").toBool(), true);

        // Turning control off takes it off the list right away.
        relay.publish("eve", "pc", {{"title", "x"}}, t + 37000);
        wait(phone, "phone", true, t + 37000, false);
        wait(phone, "phone", true, t + 37000, false);
        QVERIFY(phone.isEmpty());
        wait(pc, "pc", false, t + 38000, false);
        QCOMPARE(phone.value("online").toArray().size(), 0);

        // The same device twice: the older request steps aside.
        QJsonObject first{{"seq", phone.value("seq")}}, second = first;
        wait(first, "phone", true, t + 39000, false);
        QVERIFY(first.isEmpty());
        wait(second, "phone", true, t + 39000, false);
        QVERIFY(first.value("replaced").toBool());
    }

    void devicesNeedALogin()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        Api api(store);
        Status said = Status::Ok;
        api.devicesWait("bogus", {{"device", "x"}}, [&](QHttpServerResponse r) { said = r.statusCode(); });
        QCOMPARE(said, Status::Unauthorized);
        QCOMPARE(api.devicesState("bogus", {}).statusCode(), Status::Unauthorized);
        QCOMPARE(api.devicesCommand("bogus", {}).statusCode(), Status::Unauthorized);
    }

    void lockoutAfterFiveFailures()
    {
        LoginLimiter l;
        for (int i = 0; i < 5; ++i)
            l.failed("eve");
        QVERIFY(l.blocked("eve"));
        QVERIFY(!l.blocked("bob"));
    }

    void passwordHashRoundTrip()
    {
        const QString h = Auth::hashPassword("correct horse");
        QVERIFY(Auth::verifyPassword("correct horse", h));
        QVERIFY(!Auth::verifyPassword("correct horsE", h));
        QVERIFY(h != Auth::hashPassword("correct horse"));   // salted
    }

    // Whoever gets a sync account gets the others too, when a service for that is set.
    void accountsForNewPeople()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        Api api(store);
        QTcpServer accounts;
        QVERIFY(accounts.listen(QHostAddress::LocalHost));
        QByteArray asked;
        bool works = true;
        connect(&accounts, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *s = accounts.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [&, s] {
                asked += s->readAll();
                if (!asked.contains("\"username\""))
                    return;
                s->write(works ? "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n{\"logins\":{\"abs\":{\"username\":\"anna\"}},\"taken\":[\"Navidrome\"],\"token\":\"x\"}"
                               : "HTTP/1.1 500 No\r\nConnection: close\r\n\r\n");
                s->disconnectFromHost();
            });
        });
        const auto link = [&](const QString &name, const QString &invite) {
            asked.clear();
            QJsonObject got;
            bool answered = false;
            api.linkWithAccounts({{"invite", invite}, {"profileId", QUuid::createUuid().toString(QUuid::WithoutBraces)}, {"username", name}, {"password", "correct horse"}},
                                 [&](QHttpServerResponse r) { got = body(r); answered = true; });
            if (!QTest::qWaitFor([&] { return answered; }))
                return QJsonObject();
            return got;
        };
        QVERIFY(!link("eve", store.createInvite()).value("token").toString().isEmpty());   // not set up: as before
        QVERIFY(asked.isEmpty());
        api.setAccountsService(QUrl(QString("http://127.0.0.1:%1/accounts").arg(accounts.serverPort())), "secret");
        QVERIFY(link("anna", "WRONG").contains("error"));
        QVERIFY(asked.isEmpty());   // nothing is made without an invite code
        const QJsonObject got = link("anna", store.createInvite());
        QVERIFY(asked.contains("Bearer secret") && asked.contains("correct horse"));
        QCOMPARE(got.value("logins")["abs"]["username"].toString(), QString("anna"));
        QCOMPARE(got.value("taken").toArray().size(), 1);
        QVERIFY(got.value("token").toString().size() > 10);
        works = false;
        QVERIFY(!link("ben", store.createInvite()).value("token").toString().isEmpty());   // the sync account is there anyway
    }
};

QTEST_MAIN(SyncTest)
#include "test_sync.moc"
