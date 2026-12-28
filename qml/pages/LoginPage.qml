// LoginPage: server URL, username and password form for Audiobookshelf.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - Theme.spacing * 4, 420)
        height: form.implicitHeight + Theme.spacing * 6
        radius: Theme.radius
        color: Theme.surface
        border.color: Theme.border

        ColumnLayout {
            id: form
            anchors.fill: parent
            anchors.margins: Theme.spacing * 3
            spacing: Theme.spacing * 1.5

            Heading { level: 1; text: "Tympanicz"; color: Theme.accent }
            Text { text: qsTr("Sign in to your Audiobookshelf server"); color: Theme.textMuted; font.pixelSize: Theme.fontSize }
            TField { id: server; pasteButton: true; Layout.fillWidth: true; placeholderText: "https://abs.example.com or 192.168.1.5:13378"; text: App.addingAccount ? "" : Abs.serverUrl; inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText }
            TField { id: user; pasteButton: true; Layout.fillWidth: true; placeholderText: qsTr("Username"); text: App.addingAccount ? "" : Abs.username }
            TField { id: pass; pasteButton: true; Layout.fillWidth: true; placeholderText: qsTr("Password"); echoMode: TextInput.Password; onAccepted: go.clicked() }
            Text { visible: Abs.error.length > 0; text: Abs.error; color: Theme.accentAlt; wrapMode: Text.Wrap; Layout.fillWidth: true }
            TButton {
                id: go
                Layout.fillWidth: true
                primary: true
                enabled: !Abs.busy && server.text.length > 0 && user.text.length > 0
                text: Abs.busy ? qsTr("Signing in…") : qsTr("Sign in")
                onClicked: Abs.login(server.text, user.text, pass.text)
            }
            TButton { Layout.fillWidth: true; visible: !App.addingAccount; text: qsTr("Set up with a code instead"); onClicked: Nav.setUp() }
            TButton {
                Layout.fillWidth: true
                visible: App.addingAccount
                text: qsTr("Cancel")
                onClicked: App.addingAccount = false
            }
        }
    }
}
