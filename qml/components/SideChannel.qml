// SideChannel: compact strip for the second playback channel (music beside an audiobook, or the
// other way round): cover, title, play/pause, its own volume, and close. Shown in both shells.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: strip
    readonly property var p: Mixer.side
    visible: p.loaded
    implicitHeight: 52
    radius: Theme.radiusLarge
    color: Theme.surface

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spacing
        anchors.rightMargin: Theme.spacing
        spacing: Theme.spacing
        Cover { Layout.preferredWidth: 36; Layout.preferredHeight: 36; source: strip.p.cover; fallbackText: strip.p.title }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Heading { Layout.fillWidth: true; text: strip.p.title; font.pixelSize: Theme.fontSize * 1.2 }
            Text { Layout.fillWidth: true; text: strip.p.chapterTitle || strip.p.author; color: Theme.textMuted; elide: Text.ElideRight }
        }
        Icon { name: "volume-2"; size: 16; color: Theme.textMuted }
        Seekbar {
            Layout.preferredWidth: Math.min(140, strip.width / 5)
            from: 0; to: 1
            value: strip.p.volume
            onMoved: strip.p.volume = value
        }
        IconButton { iconName: "rotate-ccw"; tip: qsTr("Skip back"); onClicked: strip.p.skipBack() }
        IconButton { iconName: strip.p.playing ? "pause" : "play"; tip: qsTr("Play / pause"); onClicked: strip.p.toggle() }
        IconButton { iconName: "x"; tip: qsTr("Stop this channel"); onClicked: strip.p.unload() }
    }
    // Progress pill inset from the rounded corners so it never spills past them.
    Rectangle {
        id: track
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                  leftMargin: strip.radius; rightMargin: strip.radius; bottomMargin: 4 }
        height: 2
        radius: 1
        color: Theme.border
        Rectangle { width: track.width * strip.p.position / Math.max(1, strip.p.duration); height: parent.height; radius: 1; color: Theme.accent }
    }
}
