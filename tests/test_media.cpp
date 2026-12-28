// Tests for the media module: byte ranges, and MediaStore against a fake server: streaming through a lost
// connection, jumping, fetching a part of a book, and going on after a restart.
#include <QTest>

#include "FakeServer.h"
#include "media/ByteRanges.h"
#include "media/MediaStore.h"
#include "media/MediaWorker.h"
#include "player/PlayerEngine.h"

#include <QDir>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtEndian>

class MediaTest : public QObject
{
    Q_OBJECT
    FakeServer m_server;
    QByteArray m_whole;
    QTemporaryDir m_dir;
    qint64 m_sent = 0;
    int m_limit = -1;   // bytes per answer before the connection breaks
    int m_goneAt = -1;  // nothing after this place in the file is ever sent

    QVariantMap song(const QString &itemId = "nd:1", double seconds = 3)
    {
        return {{"itemId", itemId}, {"duration", seconds},
                {"tracks", QVariantList{QVariantMap{{"url", QUrl(m_server.url() + "/a.wav")}, {"startOffset", 0}, {"duration", seconds}}}}};
    }
    static QUrl first(const QVariantMap &info) { return info.value("tracks").toList().first().toMap().value("url").toUrl(); }
    static QByteArray wav(int seconds)   // 8 kHz, 16-bit, mono; not silent, so pieces in the wrong place show
    {
        const int bytes = seconds * 16000;
        QByteArray h("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\x40\x1f\0\0\x80\x3e\0\0\2\0\x10\0data\0\0\0\0", 44);
        qToLittleEndian<quint32>(bytes + 36, h.data() + 4);
        qToLittleEndian<quint32>(bytes, h.data() + 40);
        for (int i = 0; i < bytes; ++i)
            h.append(char((i / 7) % 13));
        return h;
    }
    static QByteArray box(const char *kind, const QByteArray &body)
    {
        QByteArray b(4, 0);
        qToBigEndian<quint32>(quint32(body.size() + 8), b.data());
        return b + kind + body;
    }
    QByteArray get(const QUrl &url, const QByteArray &range = {})
    {
        QNetworkAccessManager net;
        QNetworkRequest req(url);
        if (!range.isEmpty())
            req.setRawHeader("Range", range);
        QNetworkReply *r = net.get(req);
        QSignalSpy done(r, &QNetworkReply::finished);
        return done.wait(8000) && r->error() == QNetworkReply::NoError ? r->readAll() : QByteArray("failed");
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("media");
    }
    void init()
    {
        QSettings().clear();
        QDir(MediaWorker::cacheDir()).removeRecursively();
        m_whole = wav(3);
        m_limit = m_goneAt = -1;
        m_sent = 0;
        m_server.log.clear();
        m_server.setUp(false);
        m_server.setUp(true);
        m_server.answer = [this](const FakeServer::Request &r) {
            FakeServer::Reply a = FakeServer::ranged(r, m_whole);
            if (m_limit >= 0 && a.body.size() > m_limit) {
                a.claimed = a.body.size();
                a.body.truncate(m_limit);
            }
            const qsizetype range = a.headers.indexOf("bytes ");
            const qint64 from = range < 0 ? 0 : a.headers.mid(range + 6).split('-').first().toLongLong();
            if (m_goneAt >= 0 && from + a.body.size() > m_goneAt) {
                a.claimed = a.body.size();
                a.body.truncate(qMax<qint64>(0, m_goneAt - from));
            }
            m_sent += a.body.size();
            return a;
        };
    }

    void ranges()
    {
        ByteRanges r;
        r.add(10, 20);
        r.add(30, 40);
        r.add(0, 5);
        QCOMPARE(r.gap(0, 100), qMakePair(qint64(5), qint64(10)));
        QCOMPARE(r.gap(12, 25), qMakePair(qint64(20), qint64(25)));
        r.add(20, 30);
        QCOMPARE(r.end(12), 40);
        QVERIFY(r.has(10, 40) && !r.has(4, 12));
        QCOMPARE(r.total(), 35);
        QCOMPARE(r.within(0, 15), 10);
        QCOMPARE(ByteRanges::fromJson(r.toJson()).total(), 35);
        ByteRanges apart;
        apart.add(0, 10);
        apart.add(100, 110);
        apart.add(500, 510);
        QCOMPARE(apart.joined(120, 480, 50), qMakePair(qint64(110), qint64(500)));
        QCOMPARE(apart.joined(200, 300, 50), qMakePair(qint64(200), qint64(300)));
        r.add(1, 100);
        QCOMPARE(r.end(0), 100);
    }
    void aSongConvertedOnTheFlyEndsProperly()
    {
        m_server.answer = [this](const FakeServer::Request &) { return FakeServer::Reply{200, m_whole, -2}; };   // no length
        MediaStore store;
        const QUrl url = first(store.stream(song("nd:fly")));
        QCOMPARE(get(url), m_whole);
        PlayerEngine p;   // took the end for a broken connection, and opened it again
        QSignalSpy finished(&p, &PlayerEngine::finished), playing(&p, &PlayerEngine::playingChanged);
        p.load(store.stream(song("nd:fly")));
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(p.error().isEmpty());
        QCOMPARE(playing.count(), 2);   // on, and off at the end
    }
    void streamsAndKeeps()
    {
        MediaStore store;
        const QUrl url = first(store.stream(song()));
        QCOMPARE(url.host(), QString("127.0.0.1"));
        QCOMPARE(get(url), m_whole);
        QCOMPARE(get(url, "bytes=1000-1999"), m_whole.mid(1000, 1000));
        m_server.setUp(false);
        QCOMPARE(get(url), m_whole);   // again, without the server
        QVERIFY(m_sent <= m_whole.size());
        QUrl wrong = url;
        wrong.setPath("/guess/" + url.path().section('/', 2));
        QCOMPARE(get(wrong), QByteArray("failed"));
    }
    void aBreakingConnectionIsNotNoticed()
    {
        m_limit = 15000;   // breaks four times
        MediaStore store;
        QCOMPARE(get(first(store.stream(song()))), m_whole);
    }
    void aServerWithoutRangesWorksToo()
    {
        m_server.answer = [this](const FakeServer::Request &) { return FakeServer::Reply{200, m_whole}; };
        MediaStore store;
        QCOMPARE(get(first(store.stream(song())), "bytes=20000-"), m_whole.mid(20000));
    }
    void aMissingSongFailsAtOnce()
    {
        m_server.answer = [](const FakeServer::Request &) { return FakeServer::Reply{404, "gone"}; };
        MediaStore store;
        QCOMPARE(get(first(store.stream(song()))), QByteArray("failed"));
        m_server.setUp(false);   // and one that isn't there while offline doesn't hang
        QCOMPARE(get(first(store.stream(song("nd:2")))), QByteArray("failed"));
    }
    void refusedLoginAsksForANewAddress()
    {
        const auto good = m_server.answer;
        m_server.answer = [good](const FakeServer::Request &r) { return r.path.contains("new") ? good(r) : FakeServer::Reply{401, "no"}; };
        MediaStore store;
        connect(&store, &MediaStore::urlNeeded, &store, [&](const QString &id) { store.setUrl(id, QUrl(m_server.url() + "/a.wav?new")); });
        QCOMPARE(get(first(store.stream(song()))), m_whole);
    }
    void fetchGoesOnAfterARestart()
    {
        const QString path = m_dir.filePath("book/track.wav");
        m_limit = 30000;
        {
            MediaStore store;
            QSignalSpy trouble(&store, &MediaStore::fetchTrouble);
            store.fetch("x", path, QUrl(m_server.url() + "/a.wav"), 3);
            QVERIFY(trouble.wait());
        }
        QVERIFY(!QFile::exists(path) && QFile::exists(path + ".part"));
        m_limit = -1;
        MediaStore store;
        QSignalSpy done(&store, &MediaStore::fetched);
        store.fetch("x", path, QUrl(m_server.url() + "/a.wav"), 3);
        QVERIFY(done.wait());
        QCOMPARE(done.first().at(1).toBool(), true);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), m_whole);
        QCOMPARE(m_sent, m_whole.size());   // nothing twice
        QVERIFY(!QFile::exists(path + ".have"));
    }
    void aDownloadUsesWhatWasStreamed()
    {
        MediaStore store;
        QCOMPARE(get(first(store.stream(song()))), m_whole);
        QSignalSpy done(&store, &MediaStore::fetched);
        const QString path = m_dir.filePath("s/track.wav");
        store.fetch(MediaStore::idFor("nd:1", {}, 0), path, QUrl(m_server.url() + "/a.wav"), 3);
        QVERIFY(done.wait());
        QCOMPARE(QFileInfo(path).size(), m_whole.size());
        QCOMPARE(m_sent, m_whole.size());
    }
    void partOfABookWithItsIndexAtTheEnd()
    {
        // A 100 000 s "m4b" of 100 MB: ftyp, mdat, moov.
        const QByteArray index(300000, 'i');
        m_whole = box("ftyp", QByteArray(16, 'f')) + box("mdat", QByteArray(100000000, 'a')) + box("moov", index);
        MediaStore store;
        QSignalSpy done(&store, &MediaStore::fetched);
        store.fetch("m", m_dir.filePath("m/track.m4b"), QUrl(m_server.url() + "/a.m4b"), 100000, 0.5, 0.6);
        QVERIFY(done.wait(10000));
        QCOMPARE(done.first().at(1).toBool(), false);
        QFile have(m_dir.filePath("m/track.m4b.have"));
        QVERIFY(have.open(QIODevice::ReadOnly));
        const ByteRanges r = ByteRanges::fromJson(QJsonDocument::fromJson(have.readAll()).object().value("have").toArray());
        QVERIFY(r.has(0, 200000));
        QVERIFY(r.has(50000000, 60000000));
        QVERIFY(r.has(m_whole.size() - index.size() - 8, m_whole.size()));
        QVERIFY2(r.total() < 14000000, qPrintable(QString::number(r.total())));
    }
    void aChangedFileStartsOver()
    {
        const QString path = m_dir.filePath("c/track.wav");
        m_limit = 30000;
        {
            MediaStore store;
            QSignalSpy trouble(&store, &MediaStore::fetchTrouble);
            store.fetch("c", path, QUrl(m_server.url() + "/a.wav"), 3);
            QVERIFY(trouble.wait());
        }
        m_limit = -1;
        m_whole = wav(4);
        MediaStore store;
        QSignalSpy done(&store, &MediaStore::fetched);
        store.fetch("c", path, QUrl(m_server.url() + "/a.wav"), 4);
        QVERIFY(done.wait());
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), m_whole);
    }
    void playbackRidesOutADropout()
    {
        if (!QMediaPlayer().isAvailable())
            QSKIP("no media backend here");
        m_whole = wav(60);
        m_goneAt = 300000;   // 18 s, then the network is gone for a while
        MediaStore store;
        PlayerEngine p;
        QSignalSpy failed(&p, &PlayerEngine::failed), finished(&p, &PlayerEngine::finished), stalled(&store, &MediaStore::stalled);
        QVariantMap info = song("nd:1", 60);
        info.insert("currentTime", 17.0);
        connect(&store, &MediaStore::stalled, &store, [&](const QString &, bool on) { if (on) m_server.setUp(false); });
        p.load(store.stream(info));
        QTRY_VERIFY(p.position() > 17.2);
        QTRY_VERIFY_WITH_TIMEOUT(!stalled.isEmpty(), 8000);
        QTest::qWait(3000);
        m_goneAt = -1;
        m_server.setUp(true);
        store.networkIsBack();
        QTRY_VERIFY_WITH_TIMEOUT(p.position() > 20, 10000);
        QVERIFY(p.playing() && p.error().isEmpty());
        QCOMPARE(failed.count(), 0);
        QCOMPARE(finished.count(), 0);
    }
};

QTEST_MAIN(MediaTest)
#include "test_media.moc"
