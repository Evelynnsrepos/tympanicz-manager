// Unit tests for PlaybackQueue: ordering, repeat modes, shuffle keeping the current entry, edits.
#include <QSettings>
#include <QTest>

#include "player/PlaybackQueue.h"

static QVariantList three()
{
    return {QVariantMap{{"itemId", "a"}}, QVariantMap{{"itemId", "b"}}, QVariantMap{{"itemId", "c"}}};
}
static QString id(const QVariantMap &m) { return m.value("itemId").toString(); }

class QueueTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("tympanicz-tests");
        QCoreApplication::setApplicationName("queue");
    }
    void init()
    {
        QSettings().clear();
    }
    void advancesAndStops()
    {
        PlaybackQueue q;
        q.setList(three(), 0);
        QCOMPARE(id(q.next(true)), QString("b"));
        QCOMPARE(id(q.next(true)), QString("c"));
        QVERIFY(q.next(true).isEmpty());
    }
    void repeatAllWraps()
    {
        PlaybackQueue q;
        q.setList(three(), 2);
        q.setRepeat("all");
        QCOMPARE(id(q.next(true)), QString("a"));
    }
    void repeatOneStays()
    {
        PlaybackQueue q;
        q.setList(three(), 1);
        q.setRepeat("one");
        QCOMPARE(id(q.next(true)), QString("b"));
        QCOMPARE(id(q.next(false)), QString("c"));   // manual next still moves on
    }
    void shuffleKeepsCurrentAndAll()
    {
        PlaybackQueue q;
        q.setList(three(), 1);
        q.setShuffle(true);
        QCOMPARE(id(q.current()), QString("b"));
        QCOMPARE(q.entries().size(), 3);
        q.setShuffle(false);
        QCOMPARE(id(q.current()), QString("b"));
        QCOMPARE(q.index(), 1);
    }
    void songsNobodyChoseComeLast()
    {
        const auto ids = [](const PlaybackQueue &q) {
            QStringList out;
            for (const QVariant &v : q.entries())
                out << id(v.toMap());
            return out.join("");
        };
        PlaybackQueue q;
        q.setList(three(), 2);
        q.addAuto({QVariantMap{{"itemId", "x"}}, QVariantMap{{"itemId", "y"}}});
        QVERIFY(q.hasNext());
        q.add({{"itemId", "d"}});
        QCOMPARE(ids(q), QString("abcdxy"));
        PlaybackQueue again;   // after a restart they are still known
        again.add({{"itemId", "e"}});
        QCOMPARE(ids(again), QString("abcdexy"));
        q.jumpTo(4);   // x plays: it stays, y goes
        q.dropAuto();
        QCOMPARE(ids(q), QString("abcdx"));
        QCOMPARE(q.index(), 4);
        q.addAuto({QVariantMap{{"itemId", "z"}}});
        q.setRepeat("all");
        QCOMPARE(ids(q), QString("abcdx"));
    }
    void playNextAndRemove()
    {
        PlaybackQueue q;
        q.setList(three(), 0);
        q.playNext(QVariantMap{{"itemId", "x"}});
        QCOMPARE(id(q.next(false)), QString("x"));
        q.removeAt(0);   // remove "a" before the cursor
        QCOMPARE(id(q.current()), QString("x"));
    }
    void removingWhatPlaysSkipsNothing()
    {
        PlaybackQueue q;
        q.setList(three(), 0);
        q.removeAt(0);
        QCOMPARE(q.index(), -1);   // "a" is still playing, but no longer in the list
        QVERIFY(q.hasNext());
        q.playNext(QVariantMap{{"itemId", "x"}});
        QCOMPARE(id(q.next(true)), QString("x"));
        QCOMPARE(id(q.next(true)), QString("b"));
        QCOMPARE(id(q.next(true)), QString("c"));
        q.removeAt(2);
        QVERIFY(!q.hasNext());
        q.setShuffle(true);
        q.setShuffle(false);
        QVERIFY(q.next(true).isEmpty());
        QCOMPARE(id(q.previous()), QString("x"));   // in the order they were added
        q.clear();
        QVERIFY(!q.hasNext() && q.next(true).isEmpty());
    }
    void knowsWhenAnAlbumPlays()
    {
        PlaybackQueue q;
        const auto song = [](const char *id, const char *album) { return QVariantMap{{"itemId", id}, {"album", album}}; };
        q.setList({song("a", "One"), song("b", "One"), song("c", "Two"), song("d", ""), song("e", "")}, 0);
        QVERIFY(q.inAlbum("a") && q.inAlbum("b"));
        QVERIFY(!q.inAlbum("c") && !q.inAlbum("d") && !q.inAlbum("e") && !q.inAlbum("x"));
    }
};

QTEST_MAIN(QueueTest)
#include "test_queue.moc"
