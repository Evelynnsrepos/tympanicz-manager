// TField: themed single-line text input.
import QtQuick
import QtQuick.Controls

TextField {
    color: Theme.text
    placeholderTextColor: Theme.textMuted
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    font.pixelSize: Theme.fontSize
    padding: Theme.spacing * 1.5
    background: Rectangle {
        radius: Theme.radiusSmall
        color: Theme.surface
        border.color: parent.activeFocus ? Theme.accent : Theme.border
    }
}
