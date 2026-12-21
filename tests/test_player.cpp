// PlayerEngine tests with real (generated) audio files: books made of one file per chapter must keep playing when
// a chapter ends and when jumping into another one.
#include <QTest>

#include "player/PlayerEngine.h"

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
};

QTEST_MAIN(PlayerTest)
#include "test_player.moc"
