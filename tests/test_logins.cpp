// Tests for the logins kept on the sync server (LoginVault): the encryption, the addresses, and a second device that only
// signs in to the sync server.
#include <QJsonArray>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "account/LocalDocs.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "sources/FetchClient.h"
#include "sources/NavidromeSource.h"
#include "transfer/LoginVault.h"

namespace {
// Everything an app has for this. Settings, files and secrets are shared by the process, so only one at a time.
struct App {
    Profile profile;
    SyncClient sync{&profile};
    AbsClient abs;
    NavidromeSource music;
    FetchClient fetch;
    LoginVault vault{&abs, &music, &fetch, &sync};
    App() { abs.restoreSession(); }
};

// The part of the sync server that these tests need, with Audiobookshelf and Navidrome on the same port.
struct Servers {
    FakeServer http;
    QMap<QString, QJsonObject> docs;
    QByteArray uploaded;   // everything the server ever got as documents
    QJsonObject given;     // more for the answer to /link
    int absLogins = 0;
    qint64 stamp = 0;
    QString absPassword = "abs password";
    Servers()
    {
        http.answer = [this](const FakeServer::Request &r) -> FakeServer::Reply {
            const QJsonObject body = QJsonDocument::fromJson(r.body).object();
            const auto json = [](const QJsonObject &o) { return FakeServer::Reply{200, QJsonDocument(o).toJson()}; };
            if (r.path == "/api/v1/login" || r.path == "/api/v1/link") {
                if (body["password"].toString() != "sync password")
                    return {401, R"({"error":"wrong username or password"})"};
                QJsonObject o = r.path.endsWith("link") ? given : QJsonObject();
                o.insert("token", "t");
                o.insert("username", "eve");
                o.insert("accountId", "7b1f0000-0000-4000-8000-000000000001");
                return json(o);
            }
            if (r.path.startsWith("/api/v1/sync")) {
                if (r.verb == "GET") {
                    QJsonArray all;
                    for (const QJsonObject &d : std::as_const(docs))
                        all.append(d);
                    return json({{"docs", all}});
                }
                uploaded += r.body;
                for (const QJsonValue &v : body["docs"].toArray()) {
                    QJsonObject d = v.toObject();
                    d.insert("changed", ++stamp);
                    docs.insert(d["key"].toString(), d);
                }
                return {};
            }
            if (r.path == "/login") {
                ++absLogins;
                return body["password"].toString() == absPassword ? FakeServer::Reply{200, R"({"user":{"username":"eve","accessToken":"a","refreshToken":"r"}})"}
                                                                  : FakeServer::Reply{401, "no"};
            }
            if (r.path == "/api/authorize")
                return {200, R"({"user":{"username":"eve"}})"};
            if (r.path.startsWith("/rest/"))
                return {200, R"({"subsonic-response":{"status":"ok"}})"};
            return {};
        };
    }
};

void newDevice()
{
    QSettings().clear();
    fakeSecrets().clear();
    for (const QString kind : {"login", "theme", "queue", "plays"})
        for (const QString &f : LocalDocs::files(kind))
            LocalDocs::write(kind + '/' + f, {}, true);
}
}

class LoginsTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("logins");
    }
    void init() { newDevice(); }
    void cleanupTestCase() { newDevice(); }

    void box()
    {
        const QByteArray key(32, 'k');
        const QJsonObject login{{"password", QString(100, 'p')}};
        const QByteArray one = LoginVault::seal(key, "abs", login), two = LoginVault::seal(key, "abs", login);
        QVERIFY(one != two);
        QVERIFY(!QByteArray::fromBase64(one).contains("ppp"));
        QCOMPARE(LoginVault::open(key, "abs", one), login);
        QVERIFY(LoginVault::open(QByteArray(32, 'x'), "abs", one).isEmpty());
        QVERIFY(LoginVault::open(key, "music", one).isEmpty());   // the server can't hand one service's login to another
        QVERIFY(LoginVault::open({}, "abs", one).isEmpty());
        QByteArray changed = QByteArray::fromBase64(one);
        for (const qsizetype at : {qsizetype(0), qsizetype(20), changed.size() - 1}) {
            QByteArray c = changed;
            c[at] ^= 1;
            QVERIFY(LoginVault::open(key, "abs", c.toBase64()).isEmpty());
        }
        QVERIFY(LoginVault::open(key, "abs", one.left(20)).isEmpty());
    }

    void addresses_data()
    {
        QTest::addColumn<QString>("server");
        QTest::addColumn<QString>("then");
        QTest::addColumn<QString>("now");
        QTest::addColumn<QString>("here");
        const QString lan = "http://192.168.1.5:8787", tail = "https://t.x.ts.net:18787";
        QTest::newRow("same") << "http://192.168.1.5:13378" << lan << lan << "http://192.168.1.5:13378";
        QTest::newRow("away") << "http://192.168.1.5:13378" << lan << tail << "https://t.x.ts.net:23378";
        QTest::newRow("home again") << "https://t.x.ts.net:23378" << tail << lan << "http://192.168.1.5:13378";
        QTest::newRow("the server's own view") << "http://localhost:4533" << "http://localhost:8787" << tail << "https://t.x.ts.net:14533";
        QTest::newRow("on the server itself") << "http://localhost:13378" << lan << lan << "http://192.168.1.5:13378";
        QTest::newRow("elsewhere") << "https://abs.example.org" << lan << tail << "https://abs.example.org";
        QTest::newRow("domain") << "http://192.168.1.5:13378" << lan << "https://sync.example.org" << "http://192.168.1.5:13378";
    }
    void addresses()
    {
        QFETCH(QString, server);
        QFETCH(QString, then);
        QFETCH(QString, now);
        QTEST(LoginVault::addressHere(server, then, now), "here");
    }

    void secondDevice()
    {
        Servers s;
        const QString url = s.http.url();
        {
            App pc;
            pc.abs.login(url, "eve", "abs password");   // before the sync server, as in the first setup
            QTRY_VERIFY(pc.abs.loggedIn());
            pc.sync.linkProfile(url, "invite", "eve", "sync password");
            QTRY_VERIFY_WITH_TIMEOUT(pc.sync.vaultOpen(), 20000);
            pc.music.signIn(url, "eve", "music password");
            QTRY_VERIFY(pc.music.signedIn());
            pc.fetch.configure(url, "fetch secret");
            QTRY_VERIFY_WITH_TIMEOUT(s.docs.contains("login/abs.json") && s.docs.contains("login/music.json") && s.docs.contains("login/fetch.json"), 20000);
            QCOMPARE(pc.vault.saved().size(), 3);
            QVERIFY(!s.uploaded.contains("abs password") && !s.uploaded.contains("fetch secret"));
        }
        newDevice();
        {
            App phone;
            QSignalSpy signedIn(&phone.vault, &LoginVault::signedIn);
            phone.sync.signIn(url, "eve", "sync password");
            QTRY_VERIFY_WITH_TIMEOUT(phone.abs.loggedIn() && phone.music.signedIn() && phone.fetch.configured(), 20000);
            QCOMPARE(phone.fetch.token(), QString("fetch secret"));
            QCOMPARE(signedIn.size(), 1);
            // Getting them is no change that goes back up.
            const qint64 before = s.stamp;
            QTRY_VERIFY(!phone.sync.busy());
            phone.sync.syncNow();
            QTest::qWait(300);
            QCOMPARE(s.stamp, before);
            // Signing out here is for here, and stays that way after a restart.
            phone.abs.logout();
            phone.sync.syncNow();
            QTest::qWait(300);
            QVERIFY(!phone.abs.loggedIn());
            QVERIFY(!s.docs["login/abs.json"]["deleted"].toBool());
        }
        {
            App phone;
            QVERIFY(phone.sync.vaultOpen() && phone.music.signedIn());
            QTest::qWait(3000);
            QVERIFY(!phone.abs.loggedIn());
            phone.sync.unlink();
            QVERIFY(LocalDocs::files("login").isEmpty() && !phone.sync.vaultOpen());
        }
    }

    void changedPassword()
    {
        Servers s;
        const QString url = s.http.url();
        {
            App pc;
            pc.sync.linkProfile(url, "invite", "eve", "sync password");
            QTRY_VERIFY_WITH_TIMEOUT(pc.sync.vaultOpen(), 20000);
            pc.abs.login(url, "eve", "abs password");
            QTRY_VERIFY_WITH_TIMEOUT(s.docs.contains("login/abs.json"), 20000);
        }
        newDevice();
        s.absPassword = "a newer one";
        s.absLogins = 0;
        App phone;
        phone.sync.signIn(url, "eve", "sync password");
        QTRY_COMPARE_WITH_TIMEOUT(phone.abs.error(), AbsClient::tr("Wrong username or password"), 20000);
        for (int i = 0; i < 3; ++i) {
            phone.sync.syncNow();
            QTest::qWait(200);
        }
        QCOMPARE(s.absLogins, 1);   // not again and again
        phone.abs.login(url, "eve", "a newer one");
        QTRY_VERIFY(phone.abs.loggedIn());
        QCOMPARE(LoginVault::open(phone.sync.vaultKey(), "abs", LocalDocs::read("login/abs.json")["box"].toString().toLatin1())["password"].toString(), QString("a newer one"));
    }

    void linkedBefore()   // a device from before there was a vault types the password once
    {
        Servers s;
        const QString url = s.http.url();
        QSettings().setValue("sync/server", url);
        QSettings().setValue("sync/username", "eve");
        fakeSecrets().insert("sync:" + url + "|eve", "old");
        App pc;
        QVERIFY(pc.sync.linked() && !pc.sync.vaultOpen());
        pc.sync.openVault("wrong");
        QTRY_COMPARE(pc.sync.status(), QString("wrong username or password"));
        QVERIFY(pc.sync.linked());   // a typing mistake signs nobody out
        pc.fetch.configure(url, "ft");
        pc.sync.openVault("sync password");
        QTRY_VERIFY_WITH_TIMEOUT(s.docs.contains("login/fetch.json"), 20000);
    }

    void withoutThePassword()   // signed in to Audiobookshelf before there was a vault
    {
        const auto key = "h." + QByteArray(R"({"type":"api","keyId":"k1","name":"Tympanicz: all my devices"})").toBase64(QByteArray::Base64UrlEncoding) + ".s";
        const auto access = "h." + QByteArray(R"({"type":"access"})").toBase64(QByteArray::Base64UrlEncoding) + ".s";
        for (const bool admin : {true, false}) {
            newDevice();
            Servers s;
            const QString url = s.http.url();
            const auto others = s.http.answer;
            s.http.answer = [&, others](const FakeServer::Request &r) -> FakeServer::Reply {
                if (r.path == "/api/api-keys")
                    return admin ? FakeServer::Reply{200, "{\"apiKey\":{\"apiKey\":\"" + key + "\"}}"} : FakeServer::Reply{403, "no"};
                return others(r);
            };
            QSettings().setValue("abs/server", url);
            QSettings().setValue("abs/username", "eve");
            fakeSecrets().insert("abs:" + url + "|eve", QString::fromLatin1(access));
            {
                App pc;
                QTRY_VERIFY(pc.abs.online());
                pc.sync.linkProfile(url, "invite", "eve", "sync password");
                if (!admin) {
                    QTRY_VERIFY_WITH_TIMEOUT(!pc.vault.note().isEmpty(), 20000);
                    continue;
                }
                QTRY_VERIFY_WITH_TIMEOUT(s.docs.contains("login/abs.json"), 20000);
            }
            newDevice();
            App phone;
            phone.sync.signIn(url, "eve", "sync password");
            QTRY_VERIFY_WITH_TIMEOUT(phone.abs.loggedIn() && phone.abs.online(), 20000);
            QCOMPARE(phone.abs.token().toLatin1(), key);
            phone.abs.logout();   // the others still need the key
            QTest::qWait(300);
            QVERIFY(!s.http.log.contains("DELETE /api/api-keys/k1"));
        }
    }

    void newPerson()   // the server made the accounts
    {
        Servers s;
        const QString at = "http://localhost:8787";   // the fake has every service on the port of the sync server
        s.given = {{"logins", QJsonObject{{"abs", QJsonObject{{"server", at}, {"username", "eve"}, {"password", "abs password"}}},
                                          {"music", QJsonObject{{"server", at}, {"username", "eve"}, {"password", "abs password"}}}}},
                   {"taken", QJsonArray{"Something"}}};
        App app;
        app.sync.linkProfile(s.http.url(), "invite", "eve", "sync password");
        QTRY_VERIFY_WITH_TIMEOUT(app.vault.saved().size() == 2, 20000);
        QVERIFY(app.vault.note().contains("Something"));
        QTRY_VERIFY(app.music.signedIn());
        QVERIFY(!s.uploaded.contains("abs password"));
    }
};

QTEST_GUILESS_MAIN(LoginsTest)
#include "test_logins.moc"
