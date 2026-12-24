// PlayerEngine tests with real (generated) audio files: books made of one file per chapter must keep playing when
// a chapter ends and when jumping into another one, and a book that is still being made must wait at its end.
#include <QTest>

#include "FakeServer.h"
#include "player/PlayerEngine.h"

#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtEndian>

class PlayerTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    QVariantMap book(int files = 2)
    {
        QVariantList tracks, chapters;
        for (int i = 0; i < files; ++i) {   // 3 s of silence each: 8 kHz, 16-bit, mono
            QByteArray wav("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\x40\x1f\0\0\x80\x3e\0\0\2\0\x10\0data\0\0\0\0", 44);
            qToLittleEndian<quint32>(48036, wav.data() + 4);
            qToLittleEndian<quint32>(48000, wav.data() + 40);
            QFile f(m_dir.filePath(QString("%1.wav").arg(i)));
            if (f.open(QIODevice::WriteOnly))
                f.write(wav + QByteArray(48000, 0));
            tracks.append(QVariantMap{{"url", QUrl::fromLocalFile(f.fileName())}, {"startOffset", i * 3.0}, {"duration", 3.0}});
            chapters.append(QVariantMap{{"title", QString::number(i)}, {"start", i * 3.0}, {"end", (i + 1) * 3.0}});
        }
        return {{"itemId", "tts_test"}, {"duration", files * 3.0}, {"tracks", tracks}, {"chapters", chapters}};
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("tympanicz-test");
        QSettings().clear();
        if (!QMediaPlayer().isAvailable())
            QSKIP("no media backend here");
    }
    void nextChapterKeepsPlaying()
    {
        PlayerEngine p;
        p.load(book());
        QTRY_VERIFY(p.position() > 0.3);
        p.nextChapter();
        QTRY_VERIFY(p.position() > 3.3);
        QVERIFY(p.playing());
        QCOMPARE(p.chapterTitle(), QString("1"));
    }
    void seekIntoAnotherFile()
    {
        PlayerEngine p;
        p.load(book());
        QTRY_VERIFY(p.position() > 0.3);
        p.seek(4.5);
        QTRY_VERIFY(p.position() > 4.6);
    }
    void rollsOverAtChapterEnd()
    {
        PlayerEngine p;
        QVariantMap b = book();
        b.insert("currentTime", 2.5);   // resumes near the end of the first file
        p.load(b);
        QTRY_VERIFY(p.position() > 3.3);
        QVERIFY(p.playing());
    }
    void waitsForChaptersStillBeingMade()
    {
        QVariantMap part = book(), whole = book();
        part.insert("tracks", QVariantList{whole.value("tracks").toList().first()});
        part.insert("chapters", QVariantList{whole.value("chapters").toList().first()});
        part.insert("duration", 3.0);
        part.insert("partial", true);
        part.insert("currentTime", 2.5);
        PlayerEngine p;
        QSignalSpy more(&p, &PlayerEngine::moreNeeded), finished(&p, &PlayerEngine::finished);
        bool saidFinished = false;
        connect(&p, &PlayerEngine::progress, this, [&](const QVariantMap &, double, double, bool f) { saidFinished |= f; });
        p.load(part);
        QTRY_VERIFY(p.waiting());
        QCOMPARE(more.count(), 1);
        QVERIFY(p.position() > 2.5);
        p.extend(whole);
        QTRY_VERIFY(p.position() > 3.3);
        QVERIFY(p.playing() && !p.waiting() && !saidFinished);
        QCOMPARE(finished.count(), 0);
        p.seek(5.5);
        QTRY_COMPARE(finished.count(), 1);   // complete now, so this end is the real one
        QVERIFY(saidFinished && !p.waiting());
    }
    void pausedAtTheEndGoesOnWithTheNewChapter()
    {
        QVariantMap part = book(), whole = book();
        part.insert("tracks", QVariantList{whole.value("tracks").toList().first()});
        part.insert("duration", 3.0);
        part.insert("partial", true);
        part.insert("currentTime", 2.5);
        PlayerEngine p;
        p.load(part);
        QTRY_VERIFY(p.waiting());
        p.pause();
        p.extend(whole);
        QTest::qWait(300);
        QVERIFY(!p.playing() && !p.waiting());
        p.play();
        QTRY_VERIFY(p.position() > 3.3);
    }
    void sleepTimerGoesOnWithTheNextItem()
    {
        PlayerEngine p;
        auto *sleep = qobject_cast<SleepTimer *>(p.sleep());
        p.load(book());
        sleep->startMinutes(30);
        QVariantMap other = book();
        other.insert("itemId", "tts_other");
        p.load(other);
        QVERIFY(sleep->active());
        p.stop();
        QVERIFY(!sleep->active());
    }
    void seekingBackFromTheSleepFadeBringsTheVolumeBack()
    {
        SleepTimer t;
        double volume = 1;
        connect(&t, &SleepTimer::volumeFactor, this, [&](double f) { volume = f; });
        t.startEndOfChapter();
        t.setChapterRemaining(2);
        QCOMPARE(volume, 0.2);
        t.setChapterRemaining(300);
        QCOMPARE(volume, 1.0);
    }
    void pauseWhileLoadingStaysPaused()
    {
        PlayerEngine p;
        QVariantMap b = book();
        b.insert("currentTime", 1.0);
        p.load(b);
        p.pause();
        QTest::qWait(700);
        QVERIFY(!p.playing());
        QCOMPARE(p.position(), 1.0);
        p.play();
        QTRY_VERIFY(p.position() > 1.2);
    }
    void oneSongOnRepeatWithACrossfade()
    {
        PlayerEngine p;
        p.setSongCrossfade(1);
        p.setNextQueued(true);
        QVariantMap b = book();
        b.insert("currentTime", 4.7);
        connect(&p, &PlayerEngine::finished, &p, &PlayerEngine::play);   // what the app does when it's the same song
        p.load(b);
        QTRY_VERIFY(p.playing() && p.position() < 1 && p.position() > 0);
        QTest::qWait(1500);   // longer than the fade
        QVERIFY(p.playing());
        p.setSongCrossfade(0);
    }
    void pauseDuringASongCrossfadeSilencesBoth()
    {
        PlayerEngine p;
        p.setSongCrossfade(2);
        p.setNextQueued(true);
        QVariantMap b = book(), other = book();
        b.insert("currentTime", 3.8);
        other.insert("itemId", "tts_other");
        connect(&p, &PlayerEngine::finished, &p, [&] { p.load(other); });
        p.load(b);
        QTRY_COMPARE(p.itemId(), QString("tts_other"));
        QTRY_VERIFY(p.playing());
        p.pause();
        for (const QMediaPlayer *d : p.decks())
            QVERIFY(d->playbackState() != QMediaPlayer::PlayingState);
        p.setSongCrossfade(0);
    }
    void seekWhileATrimLoads()
    {
        PlayerEngine p;
        p.load(book(3));
        QTRY_VERIFY(p.position() > 0.2);
        p.setTrims({QVariantMap{{"start", 1.0}, {"end", 7.0}, {"fade", 0.5}}});
        QTRY_VERIFY(p.position() >= 0.5);   // the other deck starts loading what comes after the cut
        p.setTrims({});
        p.seek(0.1);
        QTest::qWait(1200);
        QVERIFY2(p.playing() && p.position() < 3, qPrintable(QString::number(p.position())));
    }
    void aStreamThatBreaksOffGoesOnFromThere()
    {
        const QByteArray whole = song();
        FakeServer server;
        int asked = 0;
        server.answer = [&](const FakeServer::Request &) {
            return ++asked == 1 ? FakeServer::Reply{200, whole.left(16000), whole.size()} : FakeServer::Reply{200, whole};
        };
        PlayerEngine p;
        QSignalSpy failed(&p, &PlayerEngine::failed);
        p.load(streamed(server));
        QTRY_VERIFY(p.position() > 2.2);
        QCOMPARE(failed.count(), 0);
        QCOMPARE(asked, 2);
        QVERIFY(p.playing() && p.error().isEmpty());
    }
    void aStreamThatStaysAwayFailsOnceAndCanBeRetried()
    {
        const QByteArray whole = song();
        FakeServer server;
        bool there = false;
        server.answer = [&](const FakeServer::Request &) {
            return there ? FakeServer::Reply{200, whole} : FakeServer::Reply{404, "gone"};
        };
        PlayerEngine p;
        QSignalSpy failed(&p, &PlayerEngine::failed);
        QVariantMap b = streamed(server);
        b.insert("currentTime", 0.8);
        p.load(b);
        QTRY_COMPARE(failed.count(), 1);
        QTest::qWait(300);
        QCOMPARE(failed.count(), 1);
        QVERIFY(!p.playing() && !p.error().isEmpty());
        QCOMPARE(p.position(), 0.8);
        there = true;
        p.play();
        QTRY_VERIFY(p.playing() && p.position() > 1.0);
        QVERIFY(p.error().isEmpty());
    }

private:
    QByteArray song()
    {
        QFile f(book().value("tracks").toList().first().toMap().value("url").toUrl().toLocalFile());
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    QVariantMap streamed(const FakeServer &server)
    {
        QVariantMap b = book(1), t = b.value("tracks").toList().first().toMap();
        t.insert("url", QUrl(server.url() + "/a.wav"));
        b.insert("tracks", QVariantList{t});
        return b;
    }
};

QTEST_MAIN(PlayerTest)
#include "test_player.moc"
