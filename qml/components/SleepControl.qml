// SleepControl: the sleep timer: a rolling countdown, a Level of minutes (0 = off) and the
// "end of chapter", "+5 min" and "Off" pills. Used inline on desktop and in the phone sleep sheet.
import QtQuick
import Tympanicz

Column {
    id: ctl
    property var player: Player
    readonly property var sleep: player.sleep
    readonly property bool chaptered: player.chapters.length > 1
    spacing: Theme.spacing * 0.4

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
    Level {
        width: ctl.width
        label: qsTr("Sleep timer minutes")
        from: 0; to: 120; stepSize: 5; segments: 24
        value: ctl.sleep.active && !ctl.sleep.endOfChapter ? Math.ceil(ctl.sleep.remaining / 60) : 0
        ticks: [[15, "15"], [30, "30"], [60, "60"], [90, "90"], [120, qsTr("120 min")]]
        onMoved: (v) => v > 0 ? ctl.sleep.startMinutes(v) : ctl.sleep.cancel()
    }
    Flow {
        width: ctl.width
        spacing: Theme.spacing * 0.6
        Chip { visible: ctl.chaptered; text: qsTr("End of chapter"); iconName: "bookmark"; on: ctl.sleep.endOfChapter; onClicked: ctl.sleep.startEndOfChapter() }
        Chip { visible: ctl.sleep.active; text: qsTr("+5 min"); iconName: "plus"; onClicked: ctl.sleep.extend(5) }
        Chip { visible: ctl.sleep.active; text: qsTr("Off"); iconName: "x"; onClicked: ctl.sleep.cancel() }
    }
}
