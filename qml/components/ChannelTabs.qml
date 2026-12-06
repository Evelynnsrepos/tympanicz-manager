// ChannelTabs: the Speech / Music switch above Now playing while both channels hold an item
// (docs/ui/CHANNELS.md §3). LineTabs with a dot on each channel that is playing; picking a tab
// brings that channel to the front (a swap, rule 2). Hidden with one channel.
import QtQuick
import Tympanicz

LineTabs {
    level: 3
    visible: Mixer.both
    model: [["speech", qsTr("Speech"), Mixer.speech.playing], ["music", qsTr("Music"), Mixer.music.playing]]
    current: Mixer.focus
    onActivated: (key) => Mixer.focus = key
}
