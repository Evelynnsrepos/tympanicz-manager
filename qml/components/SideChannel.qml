// SideChannel: the desktop strip above the player bar for the channel that is not in front (music
// beside a book, or the other way round; docs/ui/CHANNELS.md §4): kind icon, cover, title (click to
// bring it to the front), its play/pause, a small volume Level (ducked part lighter) and close.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: strip
    readonly property var p: Mixer.side
    readonly property bool music: p === Mixer.music
    visible: p.loaded
    implicitHeight: 52
    radius: Theme.radiusLarge
    color: Theme.surface

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spacing
        anchors.rightMargin: Theme.spacing
        spacing: Theme.spacing
        Icon { name: strip.music ? "music" : "book-headphones"; size: 16; color: Theme.accent }
        Cover { Layout.preferredWidth: 36; Layout.preferredHeight: 36; source: strip.p.cover; fallbackText: strip.p.title }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Heading { Layout.fillWidth: true; text: strip.p.title; font.pixelSize: Theme.fontSize * 1.2 }
            Text { Layout.fillWidth: true; text: strip.p.chapterTitle || strip.p.author; color: Theme.textMuted; elide: Text.ElideRight }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: Mixer.swapFocus() }
        }
        Level {
            Layout.preferredWidth: Math.min(140, strip.width / 6)
            segments: 10
            label: qsTr("Volume")
            from: 0; to: 1; stepSize: 0.05
            value: strip.p.volume
            lightFrom: strip.music && Mixer.ducking ? strip.p.volume * Mixer.duckLevel : -1
            onMoved: (v) => strip.p.volume = v
        }
        IconButton { iconName: "sliders-vertical"; tip: qsTr("Mixer"); onClicked: Nav.openMixer() }
        IconButton { iconName: strip.p.playing ? "pause" : "play"; tip: strip.p.playing ? qsTr("Pause") : qsTr("Play"); onClicked: strip.p.toggle() }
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
