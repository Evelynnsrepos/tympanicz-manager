// TField: themed single-line text input, optionally with a paste button.
import QtQuick
import QtQuick.Controls

TextField {
    id: field
    // Shows a button that puts the clipboard's text in place of what is there. For addresses, logins and codes.
    property bool pasteButton: false
    // No auto-capital or predictive text: on Android, predictive text holds back `text` until a
    // word is committed, which left sign-in buttons disabled. Name fields override this.
    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
    color: Theme.text
    placeholderTextColor: Theme.textMuted
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    font.pixelSize: Theme.fontSize
    padding: Theme.spacing * 1.5
    rightPadding: pasteButton ? pasteIcon.width + Theme.spacing * 0.5 : padding
    IconButton {
        id: pasteIcon
        visible: field.pasteButton
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        iconName: "clipboard-paste"
        tip: qsTr("Paste")
        Accessible.name: field.placeholderText.length ? qsTr("Paste into %1").arg(field.placeholderText) : tip
        focusPolicy: Qt.NoFocus
        onClicked: {
            field.selectAll()
            field.paste()
            field.text = field.text.trim()   // copied text often brings a line break, which breaks a password
        }
    }
    background: Rectangle {
        radius: Theme.radiusSmall
        color: Theme.surface
        border.color: parent.activeFocus ? Theme.accent : Theme.border
    }
}
