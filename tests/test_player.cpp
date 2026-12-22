// PlayerEngine tests with real (generated) audio files: books made of one file per chapter must keep playing when
// a chapter ends and when jumping into another one, and a book that is still being made must wait at its end.
#include <QTest>

#include "player/PlayerEngine.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtEndian>

class PlayerTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    QVariantMap book()
    {
        QVariantList tracks, chapters;
        for (int i = 0; i < 2; ++i) {   // 3 s of silence each: 8 kHz, 16-bit, mono
            QByteArray wav("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\x40\x1f\0\0\x80\x3e\0\0\2\0\x10\0data\0\0\0\0", 44);
            qToLittleEndian<quint32>(48036, wav.data() + 4);
            qToLittleEndian<quint32>(48000, wav.data() + 40);
            QFile f(m_dir.filePath(QString("%1.wav").arg(i)));
            if (f.open(QIODevice::WriteOnly))
                f.write(wav + QByteArray(48000, 0));
            tracks.append(QVariantMap{{"url", QUrl::fromLocalFile(f.fileName())}, {"startOffset", i * 3.0}, {"duration", 3.0}});
            chapters.append(QVariantMap{{"title", QString::number(i)}, {"start", i * 3.0}, {"end", (i + 1) * 3.0}});
        }
        return {{"itemId", "tts_test"}, {"duration", 6.0}, {"tracks", tracks}, {"chapters", chapters}};
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("tympanicz-test");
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
};

QTEST_MAIN(PlayerTest)
#include "test_player.moc"
