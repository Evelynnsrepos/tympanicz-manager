// MiniPlayer: compact now-playing strip for phones: cover, title, progress, play/pause. Tap to expand.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: mini
    signal expand()
    implicitHeight: 64
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border
    clip: true

    MouseArea { anchors.fill: parent; onClicked: mini.expand() }
    // Swipe up anywhere on the strip to open the full player.
    DragHandler { target: null; yAxis.enabled: true; xAxis.enabled: false; onActiveChanged: if (!active && centroid.velocity.y < -200) mini.expand() }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing
        Cover { Layout.preferredWidth: 48; Layout.preferredHeight: 48; source: Player.cover; fallbackText: Player.title }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { Layout.fillWidth: true; text: Player.title; color: Theme.text; elide: Text.ElideRight; font.bold: true }
            Text { Layout.fillWidth: true; text: Player.chapterTitle || Player.author; color: Theme.textMuted; elide: Text.ElideRight }
        }
        IconButton { glyph: "↺"; onClicked: Player.skipBack() }
        IconButton { big: true; glyph: Player.playing ? "⏸" : "▶"; onClicked: Player.toggle() }
    }
    Rectangle {
        anchors { left: parent.left; bottom: parent.bottom }
        height: 3
        width: parent.width * Player.position / Math.max(1, Player.duration)
        color: Theme.accent
    }
}
