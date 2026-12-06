// Unit tests for ChannelMixer's pure parts: which items count as music, which channel plays them,
// where focus goes when a channel empties, and when starting one channel pauses the other.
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
        // Each kind has its own channel, so a song never replaces the book and the other way round.
        QCOMPARE(ChannelMixer::channelOf("music"), ChannelMixer::Music);
        QCOMPARE(ChannelMixer::channelOf("spoken"), ChannelMixer::Speech);
        QCOMPARE(ChannelMixer::nameOf(ChannelMixer::Music), QString("music"));
        QCOMPARE(ChannelMixer::nameOf(ChannelMixer::Speech), QString("speech"));
    }
    void focusRules()
    {
        using C = ChannelMixer;
        // Rule 3: the focused channel empties and the other holds an item: focus moves there.
        QCOMPARE(C::focusAfterUnload(C::Music, C::Music, true), C::Speech);
        // ... but not when the other is empty too, or when the unfocused channel empties.
        QCOMPARE(C::focusAfterUnload(C::Music, C::Music, false), C::Music);
        QCOMPARE(C::focusAfterUnload(C::Speech, C::Music, true), C::Speech);
    }
    void mode()
    {
        QVERIFY(ChannelMixer::pausesOther("one", true));
        QVERIFY(!ChannelMixer::pausesOther("both", true));
        QVERIFY(!ChannelMixer::pausesOther("one", false));
    }
};

QTEST_GUILESS_MAIN(MixerTest)
#include "test_mixer.moc"
