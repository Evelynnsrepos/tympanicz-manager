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
            Heading { Layout.fillWidth: true; text: Player.title; font.pixelSize: Theme.fontSize * 1.35 }
            Text { Layout.fillWidth: true; text: Player.chapterTitle || Player.author; color: Theme.textMuted; elide: Text.ElideRight }
        }
        IconButton { iconName: Theme.discCover ? "skip-back" : "rotate-ccw"; onClicked: Theme.discCover ? Player.previousChapter() : Player.skipBack() }
        IconButton { big: true; iconName: Player.playing ? "pause" : "play"; onClicked: Player.toggle() }
        IconButton { visible: Theme.discCover; iconName: "skip-forward"; onClicked: Player.nextChapter() }
    }
    // Progress pill inset from the rounded ends so it never spills past them.
    Rectangle {
        id: track
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                  leftMargin: mini.radius; rightMargin: mini.radius; bottomMargin: 4 }
        height: 3
        radius: 1.5
        color: Theme.border
        Rectangle {
            width: track.width * Player.position / Math.max(1, Player.duration)
            height: parent.height
            radius: 1.5
            color: Theme.accent
        }
    }
}
