// TButton: themed push button. "primary" uses the accent color, otherwise a subtle surface button.
import QtQuick
import QtQuick.Controls

Button {
    id: control
    property bool primary: false
    padding: Theme.spacing * 1.5
    font.pixelSize: Theme.fontSize
    contentItem: Text {
        text: control.text
        font: control.font
        color: control.primary ? Theme.accentText : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        opacity: control.enabled ? 1 : 0.5
    }
    background: Rectangle {
        radius: Theme.radiusSmall
        color: control.primary ? Theme.accent : (control.hovered ? Theme.surfaceAlt : Theme.surface)
        border.color: control.primary ? "transparent" : Theme.border
        opacity: control.down ? 0.8 : 1
    }
}
