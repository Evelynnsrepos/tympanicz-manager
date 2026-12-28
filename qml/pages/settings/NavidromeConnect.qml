// NavidromeConnect: the music server card (Navidrome or any Subsonic server): address, user and
// password to sign in, or who is signed in with Sign out and "stream as AAC". Used in Settings ›
// Connections and inline on the Music page when no server is connected (MAP.md).
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: card
    spacing: Theme.spacing * 0.6

    Heading { level: 3; text: qsTr("Music server") }
    GridLayout {
        visible: !Navidrome.signedIn
        Layout.fillWidth: true
        columns: card.width > 600 ? 4 : 1
        TField { id: ndUrl; pasteButton: true; Layout.fillWidth: true; text: Navidrome.serverUrl; placeholderText: "http://192.168.178.60:4533" }
        TField { id: ndUser; pasteButton: true; Layout.fillWidth: true; text: Navidrome.username; placeholderText: qsTr("Username") }
        TField { id: ndPass; pasteButton: true; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("Password"); onAccepted: signIn.clicked() }
        TButton { id: signIn; text: qsTr("Sign in"); primary: true; enabled: !Navidrome.busy; onClicked: Navidrome.signIn(ndUrl.text, ndUser.text, ndPass.text) }
    }
    Text {
        visible: !Navidrome.signedIn
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Theme.textMuted
        text: qsTr("Sign in to your Navidrome server (or any Subsonic-compatible one). Songs you get with \"Get music\" show up here.")
    }
    RowLayout {
        visible: Navidrome.signedIn
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; text: Navidrome.username + " @ " + Navidrome.serverUrl; color: Theme.text; elide: Text.ElideRight }
        TButton { text: qsTr("Sign out"); onClicked: Navidrome.signOut() }
    }
    TCheckBox {
        visible: Navidrome.signedIn
        text: qsTr("Stream as AAC (smaller, for mobile data)")
        checked: Navidrome.transcode
        onToggled: Navidrome.transcode = checked
    }
    Text { visible: Navidrome.error.length > 0; Layout.fillWidth: true; text: Navidrome.error; color: Theme.textMuted; wrapMode: Text.Wrap }
}
