// TrimEditor: mark parts of the playing item to always skip (intro, outro, bad parts) or a
// single part to keep. Regions show on a timeline; each has a crossfade length and preview.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: ed
    spacing: Theme.spacing
    property real markStart: -1
    property real fade: 1.0

    function setTrims(list) { Player.trims = list.sort((a, b) => a.start - b.start) }
    function addTrim(a, b) {
        if (b - a < 0.5) return
        const list = Player.trims.slice()
        list.push({ start: a, end: b, fade: ed.fade })
        setTrims(list)
    }

    // Timeline: whole item, trimmed parts shaded, playhead line.
    Rectangle {
        Layout.fillWidth: true
        height: 36
        radius: Theme.radiusSmall
        color: Theme.surfaceAlt
        border.color: Theme.border
        Repeater {
            model: Player.trims
            Rectangle {
                required property var modelData
                x: parent.width * modelData.start / Math.max(1, Player.duration)
                width: Math.max(2, parent.width * (modelData.end - modelData.start) / Math.max(1, Player.duration))
                height: parent.height
                color: Theme.accent
                opacity: 0.35
            }
        }
        Rectangle {
            visible: ed.markStart >= 0
            x: parent.width * ed.markStart / Math.max(1, Player.duration)
            width: 2; height: parent.height; color: Theme.accent
        }
        Rectangle {
            x: parent.width * Player.position / Math.max(1, Player.duration)
            width: 2; height: parent.height; color: Theme.text
        }
        MouseArea { anchors.fill: parent; onClicked: (m) => Player.seek(Player.duration * m.x / width) }
    }

    RowLayout {
        TButton {
            text: ed.markStart < 0 ? qsTr("Mark cut start") : qsTr("Cut to here (%1)").arg(App.formatTime(Player.position))
            primary: ed.markStart >= 0
            onClicked: {
                if (ed.markStart < 0) { ed.markStart = Player.position; return }
                ed.addTrim(Math.min(ed.markStart, Player.position), Math.max(ed.markStart, Player.position))
                ed.markStart = -1
            }
        }
        TButton { text: qsTr("Skip intro (up to now)"); onClicked: ed.addTrim(0, Player.position) }
        TButton { text: qsTr("Skip outro (from now)"); onClicked: ed.addTrim(Player.position, Player.duration) }
        TButton { visible: ed.markStart >= 0; text: qsTr("Cancel"); onClicked: ed.markStart = -1 }
    }
    RowLayout {
        TButton {
            text: ed.markStart < 0 ? qsTr("Keep only: mark start") : qsTr("Keep only up to here")
            onClicked: {
                if (ed.markStart < 0) { ed.markStart = Player.position; return }
                const a = Math.min(ed.markStart, Player.position), b = Math.max(ed.markStart, Player.position)
                ed.markStart = -1
                const list = []
                if (a > 0.5) list.push({ start: 0, end: a, fade: 0 })
                if (b < Player.duration - 0.5) list.push({ start: b, end: Player.duration, fade: ed.fade })
                ed.setTrims(list)
            }
        }
        Text { text: qsTr("Crossfade %1 s").arg(ed.fade.toFixed(1)); color: Theme.textMuted }
        Seekbar { Layout.fillWidth: true; from: 0; to: 4; stepSize: 0.1; value: ed.fade; onMoved: ed.fade = value }
    }

    ListView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: Player.trims
        delegate: RowLayout {
            required property var modelData
            required property int index
            width: ListView.view.width
            Text {
                Layout.fillWidth: true
                text: qsTr("Skip %1 – %2").arg(App.formatTime(modelData.start)).arg(App.formatTime(modelData.end))
                      + (modelData.fade > 0 ? qsTr(" · fade %1 s").arg(Number(modelData.fade).toFixed(1)) : "")
                color: Theme.text
            }
            TButton { text: qsTr("Preview"); onClicked: { Player.seek(Math.max(0, modelData.start - 4)); Player.play() } }
            IconButton {
                iconName: "x"
                onClicked: { const l = Player.trims.slice(); l.splice(index, 1); ed.setTrims(l) }
            }
        }
        Text {
            anchors.centerIn: parent
            visible: Player.trims.length === 0
            width: parent.width
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("No trims. Mark parts to skip every time this plays, e.g. a long intro or a bad section.")
            color: Theme.textMuted
        }
    }
}
