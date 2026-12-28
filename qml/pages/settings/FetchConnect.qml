// FetchConnect: the Get music service card (tympanicz-fetch on your own server): address and
// token. Used in Settings › Connections and inline on Music › Get music until it is connected.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: card
    property bool editing: !Fetch.configured
    spacing: Theme.spacing * 0.6

    Heading { level: 3; text: qsTr("Get music service") }
    GridLayout {
        visible: card.editing
        Layout.fillWidth: true
        columns: card.width > 600 ? 3 : 1
        TField { id: fUrl; pasteButton: true; Layout.fillWidth: true; text: Fetch.serverUrl; placeholderText: "http://192.168.178.60:8765" }
        TField { id: fToken; pasteButton: true; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("FETCH_TOKEN from the server's .env") }
        TButton { text: qsTr("Connect"); primary: true; onClicked: { Fetch.configure(fUrl.text, fToken.text); card.editing = false } }
    }
    Text {
        visible: card.editing
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Theme.textMuted
        text: qsTr("Get music uses the tympanicz-fetch service on your server (see server/README.md in the repository). Songs are downloaded there with yt-dlp and appear in your music library. Downloading from YouTube is against its terms, so keep this for personal use.")
    }
    RowLayout {
        visible: !card.editing
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; text: Fetch.serverUrl; color: Theme.text; elide: Text.ElideRight }
        TButton { text: qsTr("Change"); onClicked: card.editing = true }
    }
}
