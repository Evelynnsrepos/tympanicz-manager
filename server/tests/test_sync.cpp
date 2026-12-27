// Tests for the sync server: invites, link, login, last-write-wins sync, export, deletion.
// Calls the Api handlers directly on an in-memory database.
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

        const QJsonObject exported = body(api.exportAll(token));
        QCOMPARE(exported.value("account").toObject().value("username").toString(), QString("eve"));
        QCOMPARE(exported.value("docs").toArray().size(), 2);

        QCOMPARE(api.deleteAccount(token, {{"password", "nope nope nope"}}).statusCode(), Status::Forbidden);
        QCOMPARE(api.deleteAccount(token, {{"password", "correct horse"}}).statusCode(), Status::NoContent);
        QCOMPARE(api.pull(token, 0).statusCode(), Status::Unauthorized);
        QVERIFY(store.docsSince(id, 0).isEmpty());
        QVERIFY(store.accountByName("eve").id.isEmpty());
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
};

QTEST_MAIN(SyncTest)
#include "test_sync.moc"
