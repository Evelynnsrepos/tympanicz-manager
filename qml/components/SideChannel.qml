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
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border
    clip: true

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spacing
        anchors.rightMargin: Theme.spacing
        spacing: Theme.spacing
        Cover { Layout.preferredWidth: 36; Layout.preferredHeight: 36; source: strip.p.cover; fallbackText: strip.p.title }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { Layout.fillWidth: true; text: strip.p.title; color: Theme.text; elide: Text.ElideRight; font.bold: true }
            Text { Layout.fillWidth: true; text: strip.p.chapterTitle || strip.p.author; color: Theme.textMuted; elide: Text.ElideRight }
        }
        Text { text: "🔉"; color: Theme.textMuted }
        Seekbar {
            Layout.preferredWidth: Math.min(140, strip.width / 5)
            from: 0; to: 1
            value: strip.p.volume
            onMoved: strip.p.volume = value
        }
        IconButton { glyph: "↺"; tip: qsTr("Skip back"); onClicked: strip.p.skipBack() }
        IconButton { glyph: strip.p.playing ? "⏸" : "▶"; tip: qsTr("Play / pause"); onClicked: strip.p.toggle() }
        IconButton { glyph: "✕"; tip: qsTr("Stop this channel"); onClicked: strip.p.unload() }
    }
    Rectangle {
        anchors { left: parent.left; bottom: parent.bottom }
        height: 2
        width: parent.width * strip.p.position / Math.max(1, strip.p.duration)
        color: Theme.accent
    }
}
