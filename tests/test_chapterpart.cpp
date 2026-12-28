// Tests for pausing in the middle of a chapter (ChapterPart, ChapterVoice): where to go on in what Read4U said, the
// part file, and a whole pause and resume with a stand-in r4u that says when each sentence starts.
#include "ebook/ChapterPart.h"
#include "ebook/ChapterVoice.h"
#include "ebook/Read4USetup.h"

#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using Lines = QList<SpokenText::Line>;
using Place = std::pair<int, int>;

// 1000 Hz, one second for each line. With a file "slow" next to it the third line takes as long as it likes.
const char kR4u[] = "#!/bin/sh\n"
    "d=\"$(dirname \"$0\")\"\n"
    "if [ \"$1\" = info ]; then echo '{\"voices\":[],\"settings\":{},\"engines\":[]}'; exit; fi\n"
    "echo \"$*\" >> \"$d/args\"\n"
    "printf 'RIFF....WAVEfmt \\020\\000\\000\\000\\001\\000\\001\\000\\350\\003\\000\\000\\320\\007\\000\\000\\002\\000\\020\\000data....'\n"
    "n=0\n"
    "while read -r line; do\n"
    "    echo \"$line\" >> \"$d/heard\"\n"
    "    echo \"{\\\"at\\\": $n, \\\"text\\\": \\\"$line\\\"}\" >&2\n"
    "    [ -f \"$d/slow\" ] && [ \"$line\" = \"Three is slow.\" ] && exec sleep 60\n"
    "    head -c 2000 /dev/zero\n"
    "    n=$((n + 1))\n"
    "done\n";

class TestChapterPart : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    const QStringList m_text{"He left.", "", "Dr. Who", "stayed, for now.", "No. No.", "That is the end."};

private slots:
    void whereItIs()
    {
        const Lines said{{0, "One"}, {1, "He left."}, {2, "Doctor Who stayed, for now."}, {3, "No."}, {4, "No."}, {5, "That is the end."}};
        QCOMPARE(ChapterPart::reached(m_text, said, 9), Place(5, 5));
        QCOMPARE(ChapterPart::reached(m_text, said, 4.5), Place(0, 0));
        const Lines plainly{{0, "He left."}, {1, "Dr. Who stayed, for now."}, {2, "No."}, {3, "No."}};
        QCOMPARE(ChapterPart::reached(m_text, plainly, 9), Place(4, 2));
        QCOMPARE(ChapterPart::reached(m_text, {}, 9), Place(0, 0));   // a Read4U without --timing
    }

    void theFile()
    {
        const QString file = m_dir.filePath("p");
        ChapterPart p;
        p.next = 2;
        p.rate = 1000;
        p.lines = {{0, "He left."}};
        p.pcm = QByteArray(4000, 'x');
        QVERIFY(p.save(file, m_text));
        const ChapterPart back = ChapterPart::load(file, m_text);
        QCOMPARE(back.next, 2);
        QCOMPARE(back.seconds(), 2.0);
        QCOMPARE(back.lines.value(0).text, QString("He left."));
        QCOMPARE(back.pcm, p.pcm);
        QCOMPARE(ChapterPart::load(file, {"another text"}).next, 0);
        QVERIFY(QFile::resize(file, 90));   // the disk was full
        QCOMPARE(ChapterPart::load(file, m_text).next, 0);
        QCOMPARE(ChapterPart::load(m_dir.filePath("none"), m_text).next, 0);
    }

    // Two of three sentences are out when it is paused: only the last is spoken afterwards.
    void pauseAndResume()
    {
#ifdef Q_OS_WIN
        QSKIP("the stand-in is a shell script");
#endif
        QCoreApplication::setOrganizationName("tympanicz-test");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
        QFile f(m_dir.filePath("r4u"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(kR4u);
        f.close();
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QFile slow(m_dir.filePath("slow"));
        QVERIFY(slow.open(QIODevice::WriteOnly));

        Read4USetup r4u;
        r4u.setPath(f.fileName());
        QTRY_VERIFY(!r4u.busy());
        ChapterVoice voice(&r4u);
        QSignalSpy failed(&voice, &ChapterVoice::failed), saving(&voice, &ChapterVoice::saving);
        ChapterVoice::Job job;
        job.engine = "read4u";
        job.voice = "fast";
        job.part = m_dir.filePath("part");
        job.sentences = QStringList{"One is here.", "Two is here.", "Three is slow."};
        job.file = m_dir.filePath("chapter.m4a");
        const auto heard = [this] {
            QFile h(m_dir.filePath("heard"));
            return h.open(QIODevice::ReadOnly) ? QString::fromUtf8(h.readAll()).split('\n', Qt::SkipEmptyParts) : QStringList();
        };
        voice.speak(job);
        QVERIFY(voice.speaking());
        QTRY_COMPARE(heard().size(), 3);
        QTest::qWait(200);
        voice.stop(true);
        const ChapterPart part = ChapterPart::load(job.part, QStringList{"fast", ""} + job.sentences);
        QCOMPARE(part.next, 2);
        QCOMPARE(part.seconds(), 2.0);

        QVERIFY(QFile::remove(m_dir.filePath("heard")) && slow.remove());
        voice.speak(job);
        QTRY_COMPARE(saving.size(), 1);
        QCOMPARE(heard(), QStringList("Three is slow."));
        QCOMPARE(failed.size(), 0);
        voice.stop(true);   // while saving: everything is kept
        QCOMPARE(ChapterPart::load(job.part, QStringList{"fast", ""} + job.sentences).next, 3);
        QCOMPARE(ChapterPart::load(job.part, QStringList{"fast", ""} + job.sentences).seconds(), 3.0);
        QFile args(m_dir.filePath("args"));
        QVERIFY(args.open(QIODevice::ReadOnly));
        QVERIFY(args.readAll().contains("--voice fast"));

        // Another chapter is stopped, and this one, spoken already, is saved at once: the end of the stopped
        // program is not its failure.
        QVERIFY(slow.open(QIODevice::WriteOnly) && QFile::remove(m_dir.filePath("heard")));
        ChapterVoice::Job other = job;
        other.part = m_dir.filePath("other-part");
        voice.speak(other);
        QTRY_COMPARE(heard().size(), 3);
        voice.stop();
        voice.speak(job);
        QCOMPARE(saving.size(), 2);
        QTest::qWait(300);
        QCOMPARE(failed.size(), 0);
        voice.stop();
    }
};

QTEST_MAIN(TestChapterPart)
#include "test_chapterpart.moc"
