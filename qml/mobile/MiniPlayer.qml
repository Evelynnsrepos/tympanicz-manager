// MiniPlayer: compact now-playing strip for phones: cover (or spinning disc), title, progress, controls. Tap to expand.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: mini
    signal expand()
    implicitHeight: 64
    radius: Theme.discCover ? height / 2 : Theme.radius   // pill when the disc style is on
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
        Cover { visible: !Theme.discCover; Layout.preferredWidth: 48; Layout.preferredHeight: 48; source: Player.cover; fallbackText: Player.title }
        Disc { visible: Theme.discCover; Layout.preferredWidth: 52; Layout.preferredHeight: 52; source: Player.cover; fallbackText: Player.title; spinning: Player.playing }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { Layout.fillWidth: true; text: Player.title; color: Theme.text; elide: Text.ElideRight; font.bold: true }
            Text { Layout.fillWidth: true; text: Player.chapterTitle || Player.author; color: Theme.textMuted; elide: Text.ElideRight }
        }
        IconButton { glyph: Theme.discCover ? "⏮" : "↺"; onClicked: Theme.discCover ? Player.previousChapter() : Player.skipBack() }
        IconButton { big: true; glyph: Player.playing ? "⏸" : "▶"; onClicked: Player.toggle() }
        IconButton { visible: Theme.discCover; glyph: "⏭"; onClicked: Player.nextChapter() }
    }
    Rectangle {
        anchors { left: parent.left; bottom: parent.bottom }
        height: 3
        width: parent.width * Player.position / Math.max(1, Player.duration)
        color: Theme.accent
    }
}
