// PlayerBar: bottom mini player with cover, title/chapter, transport controls and seek bar.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: bar
    signal expand()
    implicitHeight: 84
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing * 1.5

        Cover {
            Layout.preferredWidth: 64
            Layout.preferredHeight: 64
            source: Player.cover
            fallbackText: Player.title
            MouseArea { anchors.fill: parent; onClicked: bar.expand(); cursorShape: Qt.PointingHandCursor }
        }
        ColumnLayout {
            Layout.preferredWidth: 240
            spacing: 2
            Text { Layout.fillWidth: true; text: Player.title; color: Theme.text; elide: Text.ElideRight; font.bold: true }
            Text {
                Layout.fillWidth: true
                text: Player.chapterTitle.length ? Player.chapterTitle : Player.author
                color: Theme.textMuted
                elide: Text.ElideRight
            }
        }
        IconButton { glyph: "⤮"; tip: qsTr("Shuffle"); opacity: Queue.shuffle ? 1 : 0.45; onClicked: Queue.shuffle = !Queue.shuffle }
        IconButton { glyph: "⇤"; tip: qsTr("Previous in queue"); onClicked: App.previousInQueue() }
        IconButton { glyph: "⏮"; tip: qsTr("Previous chapter"); onClicked: Player.previousChapter() }
        IconButton { glyph: "↺"; tip: qsTr("Back %1 s").arg(Player.skipBackSeconds); onClicked: Player.skipBack() }
        IconButton { big: true; glyph: Player.playing ? "⏸" : "▶"; onClicked: Player.toggle() }
        IconButton { glyph: "↻"; tip: qsTr("Forward %1 s").arg(Player.skipForwardSeconds); onClicked: Player.skipForward() }
        IconButton { glyph: "⏭"; tip: qsTr("Next chapter"); onClicked: Player.nextChapter() }
        IconButton { glyph: "⇥"; tip: qsTr("Next in queue"); onClicked: App.nextInQueue() }
        IconButton {
            glyph: Queue.repeat === "one" ? "🔂" : "🔁"
            tip: Queue.repeat === "off" ? qsTr("Repeat: off") : Queue.repeat === "all" ? qsTr("Repeat: all") : qsTr("Repeat: one")
            opacity: Queue.repeat === "off" ? 0.45 : 1
            onClicked: Queue.cycleRepeat()
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Seekbar {
                id: seek
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, Player.duration)
                value: pressed ? value : Player.position
                onMoved: Player.seek(value)
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: App.formatTime(seek.value); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.8 }
                Item { Layout.fillWidth: true }
                Text {
                    text: Player.buffering ? qsTr("Loading…") : "-" + App.formatTime((Player.duration - seek.value) / Player.rate)
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSize * 0.8
                }
            }
        }
        TButton { text: Player.rate.toFixed(2).replace(/0$/, "") + "×"; onClicked: bar.expand() }
        IconButton {
            glyph: "☾"
            tip: qsTr("Sleep timer")
            onClicked: bar.expand()
            Rectangle { visible: Player.sleep.active; width: 8; height: 8; radius: 4; color: Theme.accent; anchors { top: parent.top; right: parent.right } }
        }
        IconButton { glyph: "⌃"; tip: qsTr("Now playing"); onClicked: bar.expand() }
    }
}
