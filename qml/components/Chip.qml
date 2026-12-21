// Chip: a pill for browse modes and filters (MAP.md rule 6). Filters that are on fill with the
// accent (law V3 allows it for chips only); everything else is an outline.
import QtQuick
import QtQuick.Controls
import Tympanicz

AbstractButton {
    id: chip
    property bool on: false
    property string iconName: ""
    hoverEnabled: true
    implicitHeight: Math.max(Ui.touchMin * 0.8, row.implicitHeight + Theme.spacing)
    readonly property real sides: Theme.spacing * 2.4 + (icon.visible ? icon.width + row.spacing : 0)
    implicitWidth: label.implicitWidth + sides   // give it a smaller width and the text elides
    Accessible.name: text
    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: Theme.spacing * 0.5
            Icon {
                id: icon
                visible: chip.iconName.length > 0
                anchors.verticalCenter: parent.verticalCenter
                name: chip.iconName
                size: Theme.fontSize * 0.9
                color: label.color
            }
            Text {
                id: label
                text: chip.text
                width: Math.min(implicitWidth, chip.width - chip.sides)
                elide: Text.ElideRight
                color: chip.on ? Theme.accentText : chip.hovered ? Theme.text : Theme.textMuted
                font.pixelSize: Theme.fontSize * 0.95
                Behavior on color { ColorAnimation { duration: Motion.durShort } }
            }
        }
    }
    background: Rectangle {
        radius: Ui.pill(height)
        color: chip.on ? Theme.accent : "transparent"
        border.color: chip.on ? Theme.accent : chip.hovered ? Theme.textMuted : Theme.border
        scale: chip.down ? 0.97 : 1
        Behavior on color { ColorAnimation { duration: Motion.durShort } }
        Behavior on scale { NumberAnimation { duration: Motion.durShort; easing.type: Motion.ease } }
    }
}
