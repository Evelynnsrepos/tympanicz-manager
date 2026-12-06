// SpeedControl: playback speed for one channel: a rolling readout and a Level from 0.5× to 3×
// with preset ticks. Used inline in the desktop Now playing station and in the phone speed sheet.
import QtQuick
import Tympanicz

Column {
    id: ctl
    property var player: Player
    spacing: Theme.spacing * 0.4

    Row {
        spacing: Theme.spacing
        Heading { level: 3; text: qsTr("Speed"); anchors.verticalCenter: parent.verticalCenter }
        Roll {
            anchors.verticalCenter: parent.verticalCenter
            text: ctl.player.rate.toFixed(2) + "×"
            color: Math.abs(ctl.player.rate - 1) > 0.01 ? Theme.accent : Theme.text
            pixelSize: Theme.fontSize * 1.3
        }
    }
    Level {
        width: ctl.width
        label: qsTr("Playback speed")
        from: 0.5; to: 3.0; stepSize: 0.05; segments: 25
        value: ctl.player.rate
        ticks: [0.75, 1, 1.25, 1.5, 2, 2.5, 3]
        tickLabel: (v) => v + "×"
        onMoved: (v) => ctl.player.rate = v
    }
}
