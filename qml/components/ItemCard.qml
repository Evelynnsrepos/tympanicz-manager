// ItemCard: cover + title + author tile with a progress strip a "downloaded" badge and a "new episodes" dot.
// Right-click or long-press opens the shared item menu (law A3) unless `menu` is off (groups, albums).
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
    property bool menu: true
    property string person: author   // the author or artist "Go to" opens
    property string episodeId: ""
    property bool fresh: false         // a podcast with new episodes
    signal clicked()
    signal playClicked()
    function openMenu() { if (menu) Nav.menu({ itemId: itemId, episodeId: episodeId, title: title, author: person,
                                             mediaType: Podcasts.shows[itemId] ? "podcast" : "" }) }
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
            scale: mouse.containsMouse && !Motion.signal ? 1.03 : 1
            Behavior on scale { NumberAnimation { duration: Motion.durShort; easing.type: Motion.ease } }

            // Progress: a pill inset from the rounded corners so it never spills past them.
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                          leftMargin: art.radius * 0.7; rightMargin: art.radius * 0.7; bottomMargin: Theme.spacing * 0.8 }
                height: 4
                radius: 2
                color: Qt.rgba(0, 0, 0, 0.35)
                visible: card.progress > 0
                Segments {
                    visible: Theme.progressStyle === "segments"
                    anchors.fill: parent
                    frac: card.progress
                    off: Qt.rgba(0, 0, 0, 0.45)
                }
                Rectangle {
                    visible: Theme.progressStyle !== "segments"
                    width: Math.max(height, parent.width * Math.min(1, card.progress))
                    height: parent.height
                    radius: 2
                    color: Theme.accent
                }
            }
            Rectangle {
                visible: card.downloaded
                anchors { top: parent.top; right: parent.right; margins: Theme.spacing / 2 }
                width: 22; height: 22; radius: Ui.pill(22)
                color: Theme.accent
                Icon { anchors.centerIn: parent; name: "download"; size: 13; color: Theme.accentText }
            }
            Rectangle {
                visible: card.fresh
                anchors { top: parent.top; left: parent.left; margins: Theme.spacing }
                width: 12; height: 12; radius: Ui.pill(12)
                color: Theme.accentAlt
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("New episodes")
            }
            IconButton {
                anchors { right: parent.right; bottom: parent.bottom; margins: Theme.spacing }
                visible: mouse.containsMouse || hovered
                big: true
                iconName: "play"
                onClicked: card.playClicked()
            }
            Brackets { anchors { fill: parent; margins: -6 } shown: mouse.containsMouse }
        }
        // Signal: the title decodes again when the pointer arrives.
        Decode {
            id: titleText
            width: parent.width; target: card.title; color: Theme.text; elide: Text.ElideRight; font.pixelSize: Theme.fontSize
            Connections { target: mouse; function onContainsMouseChanged() { if (mouse.containsMouse && Motion.signal) titleText.replay() } }
        }
        Text { width: parent.width; text: card.author; color: Theme.textMuted; elide: Text.ElideRight; font.pixelSize: Theme.fontSize * 0.85 }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (mouse) => mouse.button === Qt.RightButton ? card.openMenu() : card.clicked()
        onPressAndHold: card.openMenu()
        z: -1
    }
}
