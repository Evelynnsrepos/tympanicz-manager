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
    void saysWhenThereAreNone()
    {
        Lyrics l;
        l.show("{}");
        QVERIFY(l.lines().isEmpty() && l.status().contains("No lyrics"));
        l.show(R"({"instrumental":true,"plainLyrics":null,"syncedLyrics":null})");
        QCOMPARE(l.status(), QString("Instrumental"));
        l.show(R"({"plainLyrics":"One\n\nTwo"})");
        QVERIFY(l.lines().size() == 3 && !l.synced() && l.status().isEmpty());
        l.show(R"({"plainLyrics":"One","syncedLyrics":"[00:01.00]One"})");
        QVERIFY(l.synced() && l.lineAt(2) == 0);
    }
    void signsInNamesReachTheService()
    {
        const QUrl u = Lyrics::lookupUrl("R&B + Soul", "Simon & Garfunkel", 200.4);
        QCOMPARE(u.query(QUrl::FullyEncoded), QString("track_name=R%26B%20%2B%20Soul&artist_name=Simon%20%26%20Garfunkel&duration=200"));
    }
};

QTEST_MAIN(LyricsTest)
#include "test_lyrics.moc"
