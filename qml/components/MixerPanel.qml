// MixerPanel: everything about the two channels in one place (docs/ui/CHANNELS.md §3, fixes G5):
// a row per channel (kind icon, name, title that brings it to the front, play/pause, volume Level
// with the ducked part drawn lighter), the listening mode, ducking, and Pause/Play both. Used in
// the phone Mixer sheet, the desktop Mixer and (later) the Wide column. Changes apply live.
import QtQuick
import Tympanicz

Column {
    id: mixer
    signal swapped()   // a title was tapped: the host sheet closes
    spacing: Theme.spacing * (Ui.low ? 0.8 : 1.2)

    component ChannelRow: Column {
        id: row
        property var player
        property string name
        property string iconName
        property bool isMusic: false
        width: mixer.half
        spacing: Theme.spacing * 0.2

        Item {
            width: parent.width
            height: Ui.touchMin
            Row {
                anchors { left: parent.left; right: play.left; verticalCenter: parent.verticalCenter; rightMargin: Theme.spacing }
                spacing: Theme.spacing * 0.8
                Icon { anchors.verticalCenter: parent.verticalCenter; name: row.iconName; color: Theme.accent }
                Heading { anchors.verticalCenter: parent.verticalCenter; level: 3; text: row.name }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - x
                    text: row.player.loaded ? row.player.title : row.isMusic ? qsTr("Nothing on Music") : qsTr("Nothing on Speech")
                    color: row.player.loaded ? Theme.text : Theme.textMuted
                    elide: Text.ElideRight
                    TapHandler {
                        enabled: row.player.loaded
                        onTapped: { Mixer.focus = row.isMusic ? "music" : "speech"; mixer.swapped() }
                    }
                }
            }
            IconButton {
                id: play
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                visible: row.player.loaded
                iconName: row.player.playing ? "pause" : "play"
                tip: (row.player.playing ? qsTr("Pause %1") : qsTr("Play %1")).arg(row.name)
                Accessible.name: tip
                onClicked: row.player.toggle()
            }
        }
        VolumeLevel {
            width: parent.width
            label: qsTr("%1 volume").arg(row.name)
            player: row.player
        }
        Text {
            text: Math.round(row.player.volumeLevel * 100) + " %"
                  + (row.isMusic && Mixer.ducking ? " · " + qsTr("lowered to %1 % while speech plays").arg(Math.round(Mixer.duckLevel * 100)) : "")
            color: Theme.textMuted
            font.pixelSize: Theme.fontSize * 0.85
        }
    }

    readonly property real half: Ui.low ? (width - pairs.spacing * 2) / 2 : width   // held sideways: two by two
    Flow {
        id: pairs
        width: parent.width
        spacing: mixer.spacing
        ChannelRow { player: Mixer.speech; name: qsTr("Speech"); iconName: "book-headphones" }
        ChannelRow { player: Mixer.music; name: qsTr("Music"); iconName: "music"; isMusic: true }

        Column {
            width: mixer.half
            spacing: Theme.spacing * 0.4
            Heading { level: 3; text: qsTr("Listening") }
            Flow {
                width: parent.width
                spacing: Theme.spacing * 0.6
                Chip { text: qsTr("One at a time"); on: Mixer.mode === "one"; onClicked: Mixer.mode = "one" }
                Chip { text: qsTr("Both together"); on: Mixer.mode === "both"; onClicked: Mixer.mode = "both" }
            }
        }
        Column {
            width: mixer.half
            spacing: Theme.spacing * 0.4
            Chip { text: qsTr("Lower music under speech"); iconName: Mixer.duck ? "check" : ""; on: Mixer.duck; onClicked: Mixer.duck = !Mixer.duck }
            Level {
                width: parent.width
                visible: Mixer.duck
                label: qsTr("Music level under speech")
                from: 0; to: 1; stepSize: 0.05
                value: Mixer.duckLevel
                ticks: [[0.3, "30 %"], [0.5, "50 %"], [1, "100 %"]]
                onMoved: (v) => Mixer.duckLevel = v
            }
        }
    }
    TButton {
        width: parent.width
        primary: true
        visible: Mixer.speech.loaded || Mixer.music.loaded
        iconName: Mixer.anyPlaying ? "pause" : "play"
        text: Mixer.anyPlaying ? qsTr("Pause both") : qsTr("Play both")
        onClicked: {
            const switching = !Mixer.anyPlaying && Mixer.mode === "one" && Mixer.both
            Mixer.toggleAll()
            if (switching)
                Nav.toast(qsTr("Playing both for now. One at a time comes back next time."), "", null)
        }
    }
}
