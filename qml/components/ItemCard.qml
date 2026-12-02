// ItemCard: cover + title + author tile with a progress strip and a "downloaded" badge.
import QtQuick
import Tympanicz

Item {
    id: card
    property string itemId
    property string title
    property string author
    property string cover
    property real progress: 0
    property bool downloaded: false
    signal clicked()
    signal playClicked()
    width: 170
    height: 240

    Column {
        anchors.fill: parent
        anchors.margins: Theme.spacing / 2
        spacing: Theme.spacing / 2

        Cover {
            id: art
            width: parent.width
            height: width
            radius: Theme.radiusLarge
            color: Theme.tile
            source: card.cover
            fallbackText: card.title
            scale: mouse.containsMouse ? 1.03 : 1
            Behavior on scale { NumberAnimation { duration: 120 } }

            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 4
                color: Theme.border
                visible: card.progress > 0
                Rectangle { width: parent.width * Math.min(1, card.progress); height: parent.height; color: Theme.accent }
            }
            Rectangle {
                visible: card.downloaded
                anchors { top: parent.top; right: parent.right; margins: Theme.spacing / 2 }
                width: 22; height: 22; radius: 11
                color: Theme.accent
                Text { anchors.centerIn: parent; text: "↓"; color: Theme.accentText; font.bold: true }
            }
            IconButton {
                anchors { right: parent.right; bottom: parent.bottom; margins: Theme.spacing }
                visible: mouse.containsMouse || hovered
                big: true
                glyph: "▶"
                onClicked: card.playClicked()
            }
        }
        Text { width: parent.width; text: card.title; color: Theme.text; elide: Text.ElideRight; font.pixelSize: Theme.fontSize }
        Text { width: parent.width; text: card.author; color: Theme.textMuted; elide: Text.ElideRight; font.pixelSize: Theme.fontSize * 0.85 }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        onClicked: card.clicked()
        z: -1
    }
}
