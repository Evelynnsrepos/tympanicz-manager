// Tests for Handoff: what is written for the other devices, and what one of their files does here: offered,
// followed while paused, never put over something else. Nothing plays: the songs stay paused.
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QtEndian>

#include "player/ChannelMixer.h"
#include "player/PlaybackQueue.h"
#include "player/PlayerEngine.h"
#include "sync/Handoff.h"

namespace {
QString musicFile() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/queue/music.json"; }
QVariantMap song(const QString &id) { return {{"itemId", id}, {"episodeId", ""}, {"title", "T" + id}, {"cover", "http://nd/cover?t=secret"}}; }
QVariantMap info(const QString &id)
{
    return {{"itemId", id}, {"episodeId", ""}, {"title", "T" + id}, {"duration", 200.0},
            {"tracks", QVariantList{QVariantMap{{"url", QUrl::fromLocalFile(QDir::temp().filePath("tympanicz-handoff.wav"))}, {"startOffset", 0}, {"duration", 200.0}}}}};
}
QJsonObject onDisk()
{
    QFile f(musicFile());
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}
}

class HandoffTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("handoff");
        QSettings().clear();
        QFile::remove(musicFile());
        // 200 seconds of silence, 8 kHz mono, 8 bit.
        QFile f(QDir::temp().filePath("tympanicz-handoff.wav"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray head = QByteArray::fromHex("524946460000000057415645666d74201000000001000100401f0000401f00000100080064617461");
        const quint32 size = qToLittleEndian(quint32(200 * 8000)), all = qToLittleEndian(quint32(200 * 8000 + 36));
        head.replace(4, 4, reinterpret_cast<const char *>(&all), 4);
        f.write(head + QByteArray(reinterpret_cast<const char *>(&size), 4) + QByteArray(200 * 8000, char(128)));
    }
    void goesFromDeviceToDevice()
    {
        PlayerEngine speech, music;
        ChannelMixer mixer(&speech, &music);
        PlaybackQueue sq("queue"), mq("musicQueue");
        Handoff here(&mixer, &sq, &mq);
        QSignalSpy written(&here, &Handoff::written);
        QVERIFY(here.offers().isEmpty());

        // Written, without anything that carries a login.
        mq.setList({song("nd:1"), song("nd:2"), song("nd:3")}, 1);
        music.load(info("nd:2"), false);
        music.seek(50);
        QTRY_COMPARE(written.size(), 1);
        QJsonObject state = onDisk();
        QCOMPARE(state["itemId"].toString(), QString("nd:2"));
        QCOMPARE(state["index"].toInt(), 1);
        QVERIFY(!QJsonDocument(state).toJson().contains("secret"));
        QVERIFY(here.offers().isEmpty());   // it is in the player already

        // Another device went on with the same song: this one, paused, goes along.
        const auto fromPhone = [&](const QString &id, double position) {
            state["device"] = "phone-id";
            state["deviceName"] = "Phone";
            state["itemId"] = id;
            state["title"] = "T" + id;
            state["position"] = position;
            state["at"] = state["at"].toInteger() + 1000;
            QFile f(musicFile());
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QJsonDocument(state).toJson());
            f.close();
            here.applied({"queue/music.json"});
        };
        fromPhone("nd:2", 120);
        QTRY_COMPARE(music.position(), 120.0);
        QVERIFY(here.offers().isEmpty());
        QCOMPARE(mq.entries().size(), 3);

        // Something else: only offered.
        fromPhone("nd:3", 30);
        QCOMPARE(music.itemId(), QString("nd:2"));
        QCOMPARE(here.offers().size(), 1);
        QCOMPARE(here.offers()[0].toMap().value("device").toString(), QString("Phone"));
        here.dismiss("music");
        QVERIFY(here.offers().isEmpty());
        state["index"] = 2;
        fromPhone("nd:3", 40);   // newer: offered again
        QSignalSpy resume(&here, &Handoff::resume);
        here.take("music");
        QCOMPARE(resume.size(), 1);
        QCOMPARE(resume[0][1].toDouble(), 40.0);
        QCOMPARE(mq.current().value("itemId").toString(), QString("nd:3"));
    }
    void continuesAfterARestart()
    {
        PlayerEngine speech, music;
        ChannelMixer mixer(&speech, &music);
        PlaybackQueue sq("queue"), mq("musicQueue");
        Handoff here(&mixer, &sq, &mq);
        QCOMPARE(here.offers().size(), 1);
        QVERIFY(!QSettings().value("musicQueue/items").toList().first().toMap().contains("cover"));
    }
    void volumeFromAnotherDevice()
    {
        PlayerEngine speech, music;
        ChannelMixer mixer(&speech, &music);
        QSettings().setValue("mixer/volume/music", 0.4);
        QSettings().setValue("mixer/duckLevel", 0.7);
        mixer.reload();
        QCOMPARE(music.volume(), 0.4);
        QCOMPARE(mixer.duckLevel(), 0.7);
    }
    void theSliderPositionLeavesTheSavedVolumeAsItWas()
    {
        PlayerEngine speech, music;
        ChannelMixer mixer(&speech, &music);
        QSettings().setValue("mixer/volume/music", 0.125);   // from a version whose slider was the volume itself
        mixer.reload();
        QCOMPARE(music.volume(), 0.125);
        QCOMPARE(music.volumeLevel(), 0.5);
        music.setVolumeLevel(0.2);
        QCOMPARE(QSettings().value("mixer/volume/music").toDouble(), 0.008);
        music.setVolumeLevel(1);
        QCOMPARE(music.volume(), 1.0);
        music.setVolumeLevel(-0.5);
        QCOMPARE(music.volumeLevel(), 0.0);
    }
};

QTEST_MAIN(HandoffTest)
#include "test_handoff.moc"
