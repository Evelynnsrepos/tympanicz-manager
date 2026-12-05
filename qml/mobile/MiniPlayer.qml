// MiniPlayer: compact now-playing strip for phones: cover (or spinning disc), title, progress, controls. Tap to expand.
// Shows one engine (`player`); when the other channel also holds an item, its small cover shows at the end; tap it to switch.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: mini
    signal expand()
    signal swap()
    property var player: Player
    property var other: null       // the other engine when it also holds an item (music beside a book), else null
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
        Cover { visible: !Theme.discCover; Layout.preferredWidth: 48; Layout.preferredHeight: 48; source: mini.player.cover; fallbackText: mini.player.title }
        Disc { visible: Theme.discCover; Layout.preferredWidth: 52; Layout.preferredHeight: 52; source: mini.player.cover; fallbackText: mini.player.title; spinning: mini.player.playing }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Heading { Layout.fillWidth: true; text: mini.player.title; font.pixelSize: Theme.fontSize * 1.35 }
            Text { Layout.fillWidth: true; text: mini.player.chapterTitle || mini.player.author; color: Theme.textMuted; elide: Text.ElideRight }
        }
        IconButton { iconName: Theme.discCover ? "skip-back" : "rotate-ccw"; onClicked: Theme.discCover ? mini.player.previousChapter() : mini.player.skipBack() }
        Cover {
            visible: !!mini.other
            Layout.preferredWidth: 32; Layout.preferredHeight: 32
            source: mini.other ? mini.other.cover : ""
            fallbackText: mini.other ? mini.other.title : ""
            opacity: 0.8
            MouseArea { anchors.fill: parent; onClicked: mini.swap() }   // eats the tap so the strip does not also expand
        }
        IconButton { big: true; iconName: mini.player.playing ? "pause" : "play"; onClicked: mini.player.toggle() }
        IconButton { visible: Theme.discCover; iconName: "skip-forward"; onClicked: mini.player.nextChapter() }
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
            width: track.width * mini.player.position / Math.max(1, mini.player.duration)
            height: parent.height
            radius: 1.5
            color: Theme.accent
        }
    }
}
