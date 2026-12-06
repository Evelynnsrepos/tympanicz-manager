// SleepControl: the sleep timer: a rolling countdown, a Level of minutes (0 = off) and the
// "end of chapter", "+5 min" and "Off" pills. Used inline on desktop and in the phone sleep sheet.
// With two channels loaded a scope row picks which ones it stops: both (default), Speech or Music
// (docs/ui/CHANNELS.md §7). Each channel's engine runs its own timer; this starts them together.
import QtQuick
import Tympanicz

Column {
    id: ctl
    property var player: Player
    property string scope: "both"
    readonly property bool two: Mixer.both
    readonly property var targets: !two ? [player] : scope === "speech" ? [Mixer.speech] : scope === "music" ? [Mixer.music] : [Mixer.speech, Mixer.music]
    readonly property var shown: targets.indexOf(player) >= 0 ? player : targets[0]
    readonly property var sleep: shown.sleep
    // "End of chapter" counts Speech's chapter, so it needs Speech in scope.
    readonly property var chapterPlayer: !two ? player : scope === "music" ? null : Mixer.speech
    readonly property bool chaptered: chapterPlayer !== null && chapterPlayer.chapters.length > 1
    spacing: Theme.spacing * 0.4

    function each(fn) { for (const p of targets) fn(p.sleep) }
    function startMinutes(m) { each(s => s.startMinutes(m)) }
    function cancel() { each(s => s.cancel()) }
    function endOfChapter() {
        chapterPlayer.sleep.startEndOfChapter()
        // shortcut: the other channel in scope stops at the same minute, rounded up; follow the
        // chapter exactly if people notice the gap.
        const left = (chapterPlayer.chapterEnd - chapterPlayer.position) / Math.max(0.1, chapterPlayer.rate)
        for (const p of targets)
            if (p !== chapterPlayer) p.sleep.startMinutes(Math.max(1, Math.ceil(left / 60)))
    }
    function setScope(s) {
        const was = sleep.active ? (sleep.endOfChapter ? -1 : Math.ceil(sleep.remaining / 60)) : 0
        cancel()
        scope = s
        if (was > 0) startMinutes(was)
        else if (was < 0 && chaptered) endOfChapter()
    }

    Row {
        spacing: Theme.spacing
        Heading { level: 3; text: qsTr("Sleep"); anchors.verticalCenter: parent.verticalCenter }
        Roll {
            visible: ctl.sleep.active && !ctl.sleep.endOfChapter
            anchors.verticalCenter: parent.verticalCenter
            text: App.formatTime(ctl.sleep.remaining)
            color: Theme.accent
            pixelSize: Theme.fontSize * 1.3
        }
        Text {
            visible: !ctl.sleep.active || ctl.sleep.endOfChapter
            anchors.verticalCenter: parent.verticalCenter
            text: ctl.sleep.endOfChapter ? qsTr("End of chapter") : qsTr("Off")
            color: ctl.sleep.active ? Theme.accent : Theme.textMuted
        }
    }
    Flow {
        visible: ctl.two
        width: ctl.width
        spacing: Theme.spacing * 0.6
        Chip { text: qsTr("Both"); on: ctl.scope === "both"; onClicked: ctl.setScope("both") }
        Chip { text: qsTr("Speech only"); iconName: "book-headphones"; on: ctl.scope === "speech"; onClicked: ctl.setScope("speech") }
        Chip { text: qsTr("Music only"); iconName: "music"; on: ctl.scope === "music"; onClicked: ctl.setScope("music") }
    }
    Level {
        width: ctl.width
        label: qsTr("Sleep timer minutes")
        from: 0; to: 120; stepSize: 5; segments: 24
        value: ctl.sleep.active && !ctl.sleep.endOfChapter ? Math.ceil(ctl.sleep.remaining / 60) : 0
        ticks: [[15, "15"], [30, "30"], [60, "60"], [90, "90"], [120, qsTr("120 min")]]
        onMoved: (v) => v > 0 ? ctl.startMinutes(v) : ctl.cancel()
    }
    Flow {
        width: ctl.width
        spacing: Theme.spacing * 0.6
        Chip { visible: ctl.chaptered; text: qsTr("End of chapter"); iconName: "bookmark"; on: ctl.chaptered && ctl.chapterPlayer.sleep.endOfChapter; onClicked: ctl.endOfChapter() }
        Chip { visible: ctl.sleep.active; text: qsTr("+5 min"); iconName: "plus"; onClicked: ctl.each(s => s.extend(5)) }
        Chip { visible: ctl.sleep.active; text: qsTr("Off"); iconName: "x"; onClicked: ctl.cancel() }
    }
}
