// TSpinBox: themed number field with Lucide minus / plus buttons.
import QtQuick
import QtQuick.Controls

SpinBox {
    id: control
    hoverEnabled: true
    implicitHeight: 44
    implicitWidth: 150
    contentItem: TextInput {
        text: control.displayText
        color: Theme.text
        font: control.font
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        selectByMouse: true
    }
    down.indicator: Item {
        x: 0
        height: control.height
        width: height
        Icon { anchors.centerIn: parent; name: "minus"; size: 16; color: control.down.pressed || control.down.hovered ? Theme.accent : Theme.textMuted }
    }
    up.indicator: Item {
        x: control.width - width
        height: control.height
        width: height
        Icon { anchors.centerIn: parent; name: "plus"; size: 16; color: control.up.pressed || control.up.hovered ? Theme.accent : Theme.textMuted }
    }
    background: Rectangle { radius: Theme.radiusSmall; color: Theme.surface; border.color: control.activeFocus ? Theme.accent : Theme.border }
}
