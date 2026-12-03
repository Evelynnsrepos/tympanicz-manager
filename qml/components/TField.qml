// TField: themed single-line text input.
import QtQuick
import QtQuick.Controls

TextField {
    // No auto-capital or predictive text: on Android, predictive text holds back `text` until a
    // word is committed, which left sign-in buttons disabled. Name fields override this.
    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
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
