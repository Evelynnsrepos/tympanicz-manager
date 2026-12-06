// TCheckBox: themed checkbox (also used as a radio via autoExclusive): rounded box with a Lucide
// check in the accent, label in the theme font.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

CheckBox {
    id: control
    spacing: Theme.spacing * 0.8
    hoverEnabled: true
    // In a column, take the column's width so a long label wraps instead of widening the column.
    Layout.fillWidth: true
    width: parent ? Math.min(implicitWidth, parent.width) : implicitWidth
    indicator: Rectangle {
        x: control.leftPadding
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: 22
        implicitHeight: 22
        radius: control.autoExclusive ? 11 : Theme.radiusSmall / 2
        color: control.checked ? Theme.accent : "transparent"
        border.width: 1.5
        border.color: control.checked ? Theme.accent : control.hovered ? Theme.textMuted : Theme.border
        Behavior on color { ColorAnimation { duration: Motion.durShort } }
        Icon { anchors.centerIn: parent; visible: control.checked; name: "check"; size: 15; color: Theme.accentText }
    }
    contentItem: Text {
        leftPadding: control.indicator.width + control.spacing
        text: control.text
        color: Theme.text
        wrapMode: Text.Wrap
        verticalAlignment: Text.AlignVCenter
    }
}
