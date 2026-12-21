// SpotifyConnect: the Spotify card: your own Spotify Client ID and Sign in (official login page in
// the browser), or Sign out. Used in Settings › Connections and inline on Music › Spotify.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: card
    spacing: Theme.spacing * 0.6

    Heading { level: 3; text: qsTr("Spotify") }
    GridLayout {
        visible: !Spotify.signedIn
        Layout.fillWidth: true
        columns: card.width > 600 ? 2 : 1
        TField { id: clientId; Layout.fillWidth: true; text: Spotify.clientId; placeholderText: qsTr("Client ID"); onAccepted: signIn.clicked() }
        TButton { id: signIn; text: qsTr("Sign in with Spotify"); primary: true; enabled: clientId.text.trim().length > 0; onClicked: Spotify.signIn(clientId.text) }
    }
    Text {
        visible: !Spotify.signedIn
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Theme.textMuted
        textFormat: Text.StyledText
        linkColor: Theme.accent
        onLinkActivated: (link) => Qt.openUrlExternally(link)
        text: qsTr("Uses Spotify's official API with Spotify Premium: browse here, and the music plays in the Spotify app (or any Spotify Connect speaker). One-time setup: on <a href=\"https://developer.spotify.com/dashboard\">developer.spotify.com/dashboard</a> create an app, add the redirect URI <b>%1</b>, tick Web API, and paste its Client ID here.").arg(Spotify.redirectUri)
    }
    RowLayout {
        visible: Spotify.signedIn
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; text: qsTr("Signed in to Spotify"); color: Theme.text; elide: Text.ElideRight }
        TButton { text: qsTr("Sign out"); onClicked: Spotify.signOut() }
    }
    Text { visible: Spotify.error.length > 0; Layout.fillWidth: true; text: Spotify.error; color: Theme.textMuted; wrapMode: Text.Wrap }
}
