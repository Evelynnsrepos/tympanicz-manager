// Unit tests for the navigation rules: tympanicz:// addresses (DeepLink) and which actions an
// item offers (ActionRules, law A1).
#include <QTest>

#include "app/ActionRules.h"
#include "app/DeepLink.h"

class NavTest : public QObject
{
    Q_OBJECT
private slots:
    void links()
    {
        QCOMPARE(DeepLink::parse("tympanicz://item/li_42").value("kind").toString(), QString("item"));
        QCOMPARE(DeepLink::parse("tympanicz://item/li_42").value("id").toString(), QString("li_42"));
        QCOMPARE(DeepLink::parse("tympanicz://library").value("kind").toString(), QString("place"));
        QCOMPARE(DeepLink::parse("tympanicz://library").value("id").toString(), QString("library"));
        QVERIFY(DeepLink::parse("https://item/li_42").isEmpty());
        QVERIFY(DeepLink::parse("tympanicz://item/").value("kind").toString() != "item");
        QVERIFY(DeepLink::parse("tympanicz://bogus/x").isEmpty());
        QVERIFY(DeepLink::parse("tympanicz://item/a/b").isEmpty());
        // Ids with spaces and slashes survive a round trip only when they have no slash.
        const QString author = DeepLink::make("author", "Ursula K. Le Guin");
        QCOMPARE(DeepLink::parse(author).value("id").toString(), QString("Ursula K. Le Guin"));
        QCOMPARE(DeepLink::make("place", "music"), QString("tympanicz://music"));
    }
    void actions()
    {
        const QVariantMap book { { "itemId", "li_1" }, { "author", "Mara" }, { "ebook", true } };
        QCOMPARE(ActionRules::keysFor(book, true, false),
                 QStringList({ "play", "playNext", "addToQueue", "addToPlaylist", "read", "download", "markPlayed", "goTo", "details" }));
        QVERIFY(ActionRules::keysFor(book, false, false, false, true).contains("markUnplayed"));   // also offline
        const QVariantMap show { { "itemId", "li_3" }, { "author", "Mara" }, { "mediaType", "podcast" } };
        QCOMPARE(ActionRules::keysFor(show, true, false), QStringList({ "goTo", "details" }));   // its episodes play, not the show
        // Offline: no playlist edits; a downloaded copy offers removal instead.
        QVERIFY(!ActionRules::keysFor(book, false, true).contains("addToPlaylist"));
        QVERIFY(ActionRules::keysFor(book, false, true).contains("removeDownload"));
        const QVariantMap yt { { "itemId", "yt:abc" }, { "author", "Someone" } };
        QCOMPARE(ActionRules::keysFor(yt, true, false), QStringList({ "play", "playNext", "addToQueue", "addToPlaylist" }));
        const QVariantMap song { { "itemId", "nd:7" }, { "author", "Kestrel" } };
        QCOMPARE(ActionRules::kindOf(song), QString("track"));
        QVERIFY(ActionRules::keysFor(song, true, false).contains("like") && !ActionRules::keysFor(book, true, false).contains("like"));
        QVERIFY(ActionRules::keysFor(song, true, false, true).contains("unlike"));
        QVERIFY(!ActionRules::keysFor(song, true, false).contains("details") && !ActionRules::keysFor(song, true, false).contains("markPlayed"));
        QVERIFY(ActionRules::keysFor(song, false, false).contains("addToPlaylist"));   // mixes work without Audiobookshelf
        QCOMPARE(ActionRules::kindOf({ { "itemId", "li_2" }, { "episodeId", "ep1" } }), QString("episode"));
    }
};

QTEST_GUILESS_MAIN(NavTest)
#include "test_nav.moc"
