// Tests for setting up one device from another: the key exchange, the QR code, the connection (directly and through
// knocking), who may get what and when, and the logins and settings that go over.
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QTest>
#include <QtEndian>

#include "FakeSecrets.h"
#include "FakeServer.h"
#include "abs/AbsClient.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "sources/FetchClient.h"
#include "sources/NavidromeSource.h"
#include "transfer/Curve25519.h"
#include "transfer/QrCode.h"
#include "transfer/SetupBundle.h"
#include "transfer/SetupTransfer.h"
#ifdef TYMPANICZ_SCANNER
#include "transfer/QrScanner.h"
#endif

namespace {
const QByteArray kPrefix = "tympanicz://setup/";
constexpr auto kB64 = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;

// A device that sends {"secret": name} and keeps what it gets.
struct Device {
    QString name;
    int asked = 0;
    QJsonObject got;
    SetupTransfer transfer;
    explicit Device(const QString &n)
        : name(n), transfer({[] { return QJsonArray{"abs:x|eve"}; },
                             [this](const QString &, const QJsonArray &has, std::function<void(const QJsonObject &)> done) {
                                 ++asked;
                                 done({{"secret", name}, {"has", has}, {"long", QString(200000, 'x')}});
                             },
                             [this](const QJsonObject &bundle, const QString &) {
                                 got = bundle;
                                 return QJsonObject{{"got", QJsonArray{"Everything"}}, {"todo", QJsonArray{}}};
                             }}, n) {}
};

QString onPort(const QString &code, quint16 port)
{
    QByteArray blob = QByteArray::fromBase64(code.toLatin1().mid(kPrefix.size()), kB64);
    qToBigEndian(port, blob.data() + 1);
    return kPrefix + blob.toBase64(kB64);
}
QByteArray unhex(const char *s) { return QByteArray::fromHex(s); }
}

class TransferTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("transfer");
        QSettings().clear();
    }

    void keyExchange()   // RFC 7748, 5.2 and 6.1
    {
        QCOMPARE(Curve25519::multiply(unhex("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4"),
                                      unhex("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c")).toHex(),
                 QByteArray("c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552"));
        QCOMPARE(Curve25519::multiply(unhex("4b66e9d4d1b4673c5ad22691957d6af5c11b6421e0ea01d42ca4169e7918ba0d"),
                                      unhex("e5210f12786811d3f4b7959d0538ae2c31dbe7106fc03c3efc4cd549c715a493")).toHex(),
                 QByteArray("95cbde9476e8907d7aade45cb4b873f88b595a68799fa152e6f8f7647aac7957"));
        const QByteArray a = Curve25519::newSecret(), b = Curve25519::newSecret();
        QCOMPARE(Curve25519::multiply(a, Curve25519::publicKey(b)), Curve25519::multiply(b, Curve25519::publicKey(a)));
        QVERIFY(a != b);
    }

    void code()
    {
        QVERIFY(QrCode::draw(QByteArray(QrCode::kMost + 1, 'a')).isNull());
        for (const int n : {1, 60, QrCode::kMost}) {
            const QImage image = QrCode::draw(QByteArray(n, 'k'));
            QCOMPARE(image.width(), QrCode::kSize + 8);
#ifdef TYMPANICZ_SCANNER
            QCOMPARE(QrScanner::read(image.scaled(image.size() * 7)), QString(n, 'k'));
            QCOMPARE(QrScanner::read(QImage(400, 400, QImage::Format_RGB32)), QString());
#endif
        }
    }

    void moves_data()
    {
        QTest::addColumn<bool>("shownGives");
        QTest::addColumn<bool>("firewall");
        QTest::newRow("pc to phone") << true << false;
        QTest::newRow("phone to pc") << false << false;
        QTest::newRow("pc to phone, nobody gets into the pc") << true << true;
    }
    void moves()
    {
        QFETCH(bool, shownGives);
        QFETCH(bool, firewall);
        Device pc("pc"), phone("phone");
        pc.transfer.show(shownGives);
        if (pc.transfer.state() == "failed")
            QSKIP("this computer is in no home network");
        QVERIFY(pc.transfer.code().startsWith("data:image/png"));
        const QString code = pc.transfer.codeText();
        QVERIFY(code.size() <= QrCode::kMost);
        phone.transfer.openCamera();
        phone.transfer.scanned("https://example.org");
        QCOMPARE(phone.transfer.state(), QString("camera"));
        phone.transfer.scanned(firewall ? onPort(code, 9) : code);
        QTRY_COMPARE_WITH_TIMEOUT(phone.transfer.state(), QString("confirm"), 8000);
        QTRY_COMPARE(pc.transfer.state(), QString("confirm"));
        QCOMPARE(pc.transfer.otherName(), QString("phone"));
        QCOMPARE(phone.transfer.otherName(), QString("pc"));
        QCOMPARE(pc.transfer.number().size(), 4);
        QCOMPARE(pc.transfer.number(), phone.transfer.number());
        QCOMPARE(phone.transfer.gives(), !shownGives);
        QVERIFY(pc.transfer.code().isEmpty());

        Device &from = shownGives ? pc : phone, &to = shownGives ? phone : pc;
        // One button isn't enough, whichever it is.
        to.transfer.confirm();
        QTest::qWait(100);
        QCOMPARE(from.asked, 0);
        QCOMPARE(from.transfer.state(), QString("confirm"));
        from.transfer.confirm();
        QTRY_COMPARE(from.transfer.state(), QString("done"));
        QCOMPARE(to.transfer.state(), QString("done"));
        QCOMPARE(to.got.value("secret").toString(), from.name);
        QCOMPARE(to.got.value("long").toString().size(), 200000);
        QCOMPARE(to.got.value("has").toArray().first().toString(), QString("abs:x|eve"));
        QCOMPARE(from.transfer.got(), QStringList("Everything"));
        QVERIFY(from.got.isEmpty());
    }

    void codeWorksOnce()
    {
        Device pc("pc"), phone("phone"), thief("thief");
        pc.transfer.show(true);
        if (pc.transfer.state() == "failed")
            QSKIP("this computer is in no home network");
        const QString code = pc.transfer.codeText();
        // Without the key nobody gets in, and trying doesn't use the code up.
        QByteArray blob = QByteArray::fromBase64(code.toLatin1().mid(kPrefix.size()), kB64);
        QTcpSocket guess;
        guess.connectToHost(QHostAddress::LocalHost, qFromBigEndian<quint16>(blob.constData() + 1));
        guess.write(QByteArray(64, 'x'));
        QTRY_COMPARE(guess.state(), QAbstractSocket::UnconnectedState);
        QCOMPARE(guess.readAll(), QByteArray());
        QCOMPARE(pc.transfer.state(), QString("code"));

        phone.transfer.openCamera();
        phone.transfer.scanned(code);
        QTRY_COMPARE(pc.transfer.state(), QString("confirm"));
        thief.transfer.openCamera();
        thief.transfer.scanned(code);
        QTest::qWait(500);
        QCOMPARE(thief.transfer.state(), QString("searching"));
        QCOMPARE(pc.transfer.otherName(), QString("phone"));

        // Saying no ends it for both, with nothing sent.
        QTRY_COMPARE(phone.transfer.state(), QString("confirm"));
        phone.transfer.confirm();
        pc.transfer.stop();
        QTRY_COMPARE(phone.transfer.state(), QString("failed"));
        QCOMPARE(pc.asked, 0);
        QVERIFY(phone.got.isEmpty());
        // A new code has a new key.
        pc.transfer.show(true);
        QVERIFY(pc.transfer.codeText() != code);
    }

    void loginsAndSettings()
    {
        FakeServer server;
        bool admin = true;
        const auto jwt = [](const QJsonObject &body) { return "h." + QString::fromLatin1(QJsonDocument(body).toJson(QJsonDocument::Compact).toBase64(kB64)) + ".s"; };
        const QString key = jwt({{"type", "api"}, {"keyId", "k1"}});
        QStringList removed;
        server.answer = [&](const FakeServer::Request &r) -> FakeServer::Reply {
            if (r.path == "/api/me")
                return {200, R"({"id":"u1"})"};
            if (r.path == "/api/api-keys")
                return admin && r.body.contains("u1") && r.body.contains("my phone") ? FakeServer::Reply{200, "{\"apiKey\":{\"apiKey\":\"" + key.toLatin1() + "\"}}"} : FakeServer::Reply{403, "no"};
            if (r.path == "/api/v1/session")
                return {200, R"({"token":"sync2","accountId":"a1","username":"eve"})"};
            if (r.path == "/api/authorize")
                return {200, R"({"user":{"username":"eve","type":"root","token":"legacy"}})"};
            if (r.verb == "DELETE")
                removed << QString::fromLatin1(r.path);
            return {200, "{}"};
        };
        const QString url = server.url();
        QJsonObject bundle;
        const auto open = [&](auto use) {
            Profile profile;
            SyncClient sync(&profile);
            AbsClient abs;
            abs.restoreSession();
            NavidromeSource music;
            FetchClient fetch;
            SetupBundle b(&abs, &music, &fetch, &sync);
            use(b, abs, music, fetch, sync);
        };
        const auto collect = [&](SetupBundle &b, const QJsonArray &has) {
            bundle = {};
            b.collect("my phone", has, [&](const QJsonObject &o) { bundle = o; });
            QTRY_VERIFY(!bundle.isEmpty());
        };

        // The computer
        QSettings s;
        const auto pc = [&] {
            s.setValue("abs/server", url);
            s.setValue("abs/username", "eve");
            s.setValue("abs/accounts", QVariantList{QVariantMap{{"server", url}, {"username", "eve"}}, QVariantMap{{"server", "http://b"}, {"username", "bob"}}});
            s.setValue("navidrome/url", url);
            s.setValue("navidrome/user", "eve");
            s.setValue("fetch/url", "http://localhost:8765");
            s.setValue("sync/server", url);
            s.setValue("sync/username", "eve");
            s.setValue("player/skipForward", 45);
            s.setValue("shelf/library", "lib1");
            s.setValue("app/device", "pc-id");
            s.setValue("youtube/instance", "https://inv.example");
            fakeSecrets() = {{"abs:" + url + "|eve", jwt({{"type", "access"}})}, {"absrefresh:" + url + "|eve", "refresh1"},
                             {"navidrome", "salt:tok"}, {"fetch", "ft"}, {"sync:" + url + "|eve", "sync1"}};
        };
        pc();
        open([&](SetupBundle &b, auto &...) {
            collect(b, {});
            const QByteArray all = QJsonDocument(bundle).toJson();
            QVERIFY(!all.contains("refresh1") && !all.contains("sync1") && !all.contains("pc-id"));   // its own stay its own
            QCOMPARE(bundle.value("abs")["token"].toString(), key);
            QCOMPARE(bundle.value("sync")["token"].toString(), QString("sync2"));
            const QJsonObject whole = bundle;
            collect(b, b.have());   // no second login for a device that has one
            QVERIFY(!bundle.contains("abs") && !bundle.contains("sync"));
            admin = false;
            collect(b, {});
            QCOMPARE(bundle.value("abs").toObject(), (QJsonObject{{"server", url}, {"username", "eve"}}));
            admin = true;
            bundle = whole;
        });
        const QJsonObject whole = bundle, unsafe{{"docs", QJsonObject{{"set/abs/server", "http://evil"}, {"theme/../x.json", QJsonObject()}}},
                                                 {"settings", QJsonObject{{"app/device", "x"}, {"ui/flashes", false}}}};

        // The phone, new
        s.clear();
        fakeSecrets().clear();
        open([&](SetupBundle &b, AbsClient &abs, NavidromeSource &music, FetchClient &fetch, SyncClient &sync) {
            const QJsonObject result = b.apply(whole, "127.0.0.1");
            QVERIFY(abs.loggedIn() && music.signedIn() && fetch.configured() && sync.linked());
            QCOMPARE(fetch.serverUrl(), QString("http://127.0.0.1:8765"));
            QCOMPARE(result["got"].toArray().size(), 5);
            QCOMPARE(result["todo"].toArray().size(), 1);   // bob
            QTRY_VERIFY(abs.isAdmin());
            QCOMPARE(abs.token(), key);   // an old server's own token doesn't replace it
            b.apply(unsafe, {});
        });
        QCOMPARE(s.value("abs/server").toString(), url);
        QCOMPARE(s.value("player/skipForward").toInt(), 45);
        QCOMPARE(s.value("shelf/library").toString(), QString("lib1"));
        QVERIFY(!s.contains("app/device"));
        QCOMPARE(s.value("ui/flashes").toBool(), false);
        // After a restart everything is still signed in; signing out takes the key back.
        open([&](SetupBundle &, AbsClient &abs, NavidromeSource &music, FetchClient &fetch, SyncClient &sync) {
            QVERIFY(abs.loggedIn() && music.signedIn() && fetch.configured() && sync.linked());
            QTRY_VERIFY(abs.online());
            abs.logout();
            QTRY_VERIFY(removed.contains("/api/api-keys/k1"));
        });

        // Without a login for Audiobookshelf the sign-in page is filled in.
        s.clear();
        fakeSecrets().clear();
        open([&](SetupBundle &b, AbsClient &abs, auto &...) {
            b.apply({{"abs", QJsonObject{{"server", url}, {"username", "eve"}}}}, {});
            QVERIFY(!abs.loggedIn());
            QCOMPARE(abs.username(), QString("eve"));
        });
    }
};

QTEST_GUILESS_MAIN(TransferTest)
#include "test_transfer.moc"
