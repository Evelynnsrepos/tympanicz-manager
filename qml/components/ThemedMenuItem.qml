// ThemedMenuItem: a menu entry in the theme's colors and type, with an optional Lucide icon.
import QtQuick
import QtQuick.Controls
import Tympanicz

MenuItem {
    id: entry
    property string iconName: ""
    implicitHeight: Ui.touchMin
    leftPadding: Theme.spacing * 1.2
    rightPadding: Theme.spacing * 1.2
    contentItem: Row {
        spacing: Theme.spacing
        Icon { visible: entry.iconName.length > 0; anchors.verticalCenter: parent.verticalCenter; name: entry.iconName; size: 16
               color: entry.enabled ? Theme.textMuted : Theme.border }
        Text { anchors.verticalCenter: parent.verticalCenter; text: entry.text; font.pixelSize: Theme.fontSize
               color: entry.enabled ? Theme.text : Theme.textMuted }
    }
    background: Rectangle {
        anchors { fill: parent; leftMargin: Theme.spacing * 0.4; rightMargin: Theme.spacing * 0.4 }
        radius: Theme.radiusSmall
        color: entry.highlighted ? Theme.surfaceAlt : "transparent"
    }
}
