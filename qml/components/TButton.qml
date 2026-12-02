// TButton: themed push button with an optional Lucide icon before the label.
// "primary" uses the accent color, otherwise a subtle surface button.
import QtQuick
import QtQuick.Controls

Button {
    id: control
    property bool primary: false
    property string iconName: ""
    padding: Theme.spacing * 1.5
    font.pixelSize: Theme.fontSize
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: Theme.spacing * 0.6
            opacity: control.enabled ? 1 : 0.5
            Icon {
                visible: control.iconName.length > 0
                anchors.verticalCenter: parent.verticalCenter
                name: control.iconName
                size: control.font.pixelSize * 1.05
                filled: control.iconName === "play"
                color: label.color
            }
            Text {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font: control.font
                color: control.primary ? Theme.accentText : Theme.text
            }
        }
    }
    background: Rectangle {
        radius: Theme.radiusSmall
        color: control.primary ? Theme.accent : (control.hovered ? Theme.surfaceAlt : Theme.surface)
        border.color: control.primary ? "transparent" : Theme.border
        opacity: control.down ? 0.8 : 1
    }
}
