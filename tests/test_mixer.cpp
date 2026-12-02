// Unit tests for ChannelMixer's pure parts: which items count as music, and which engine plays them.
#include <QTest>

#include "player/ChannelMixer.h"

class MixerTest : public QObject
{
    Q_OBJECT
private slots:
    void kinds()
    {
        QCOMPARE(ChannelMixer::kindOf("yt:abc", ""), QString("music"));
        QCOMPARE(ChannelMixer::kindOf("nd:42", ""), QString("music"));
        QCOMPARE(ChannelMixer::kindOf("li_1", "music"), QString("music"));
        QCOMPARE(ChannelMixer::kindOf("li_1", "book"), QString("spoken"));
        QCOMPARE(ChannelMixer::kindOf("li_1", "podcast"), QString("spoken"));
    }
    void routing()
    {
        const QString none[2] = {"", ""}, bookMain[2] = {"spoken", ""}, musicMain[2] = {"music", ""},
                      both[2] = {"spoken", "music"};
        const bool free[2] = {false, false}, mainOnly[2] = {true, false}, sideOnly[2] = {false, true},
                   full[2] = {true, true};
        QCOMPARE(ChannelMixer::pick("music", none, free), 0);          // nothing playing: main
        QCOMPARE(ChannelMixer::pick("music", bookMain, mainOnly), 1);  // book on main: music beside it
        QCOMPARE(ChannelMixer::pick("spoken", bookMain, mainOnly), 0); // another book replaces the book
        QCOMPARE(ChannelMixer::pick("spoken", musicMain, mainOnly), 1);
        QCOMPARE(ChannelMixer::pick("music", both, full), 1);         // next song replaces the song
        QCOMPARE(ChannelMixer::pick("spoken", both, full), 0);
        QCOMPARE(ChannelMixer::pick("music", both, sideOnly), 1);     // main stopped, music stays on side
        QCOMPARE(ChannelMixer::pick("spoken", both, sideOnly), 0);
    }
};

QTEST_GUILESS_MAIN(MixerTest)
#include "test_mixer.moc"
