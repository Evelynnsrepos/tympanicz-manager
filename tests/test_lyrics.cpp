// Unit tests for LRC parsing (timestamps, multiple stamps per line, ordering).
#include <QTest>

#include "lyrics/Lyrics.h"

class LyricsTest : public QObject
{
    Q_OBJECT
private slots:
    void parsesAndSorts()
    {
        const QVariantList l = Lyrics::parseLrc("[00:12.50]Second\n[00:01.00]First\n[01:02.00][00:30.00]Chorus\nno stamp");
        QCOMPARE(l.size(), 4);
        QCOMPARE(l[0].toMap()["text"].toString(), QString("First"));
        QCOMPARE(l[1].toMap()["time"].toDouble(), 12.5);
        QCOMPARE(l[2].toMap()["text"].toString(), QString("Chorus"));
        QCOMPARE(l[3].toMap()["time"].toDouble(), 62.0);
    }
};

QTEST_MAIN(LyricsTest)
#include "test_lyrics.moc"
