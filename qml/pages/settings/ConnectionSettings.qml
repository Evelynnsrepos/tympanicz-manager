// ConnectionSettings: Settings › Connections: every server Tympanicz talks to, all logins in one
// place (MAP.md): Audiobookshelf accounts (switch, sign out, add), the music server, the Get music
// service, the YouTube instance and Spotify. Logins are kept across restarts (SecretStore).
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    spacing: Theme.spacing * 2

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing * 0.6
        Heading { level: 3; text: qsTr("Audiobookshelf") }
        Repeater {
            model: Abs.accounts
            RowLayout {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                Text { text: modelData.username + " @ " + modelData.server; color: modelData.current ? Theme.accent : Theme.text; Layout.fillWidth: true; elide: Text.ElideRight }
                TButton { text: qsTr("Switch"); visible: !modelData.current; onClicked: Abs.switchAccount(index) }
                TButton { text: qsTr("Sign out"); visible: modelData.current; onClicked: { Mixer.unloadAll(); Abs.logout() } }
            }
        }
        TButton { text: Abs.accounts.length ? qsTr("Add another account") : qsTr("Connect Audiobookshelf"); onClicked: App.addingAccount = true }
    }
    NavidromeConnect { Layout.fillWidth: true }
    FetchConnect { Layout.fillWidth: true }
    YouTubeConnect { Layout.fillWidth: true }
    SpotifyConnect { Layout.fillWidth: true }
}
