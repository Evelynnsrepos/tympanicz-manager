// WeeklySheet: turns on new music every week from ListenBrainz. Off until the user does this, because it
// needs their listening history outside their server; says so first, and names the private way.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

TaskSheet {
    id: sheet
    property string preset: "opus"
    title: qsTr("Weekly new music")

    component Line: Text { Layout.fillWidth: true; wrapMode: Text.Wrap; color: Theme.textMuted }

    Flickable {   // taller than a phone
        width: parent.width
        height: Math.min(column.implicitHeight, Ui.windowHeight * 0.68)
        contentHeight: column.implicitHeight
        clip: true
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: Theme.spacing
            Line { text: qsTr("ListenBrainz suggests songs you haven't heard, based on what you play. Every week your server downloads them from YouTube into the playlist \"Weekly new music\".") }
            Line {
                color: Theme.text
                font.bold: true
                text: qsTr("This is not private: ListenBrainz gets every song you play from Navidrome, and your listening history and these playlists are public there, under your ListenBrainz name.")
            }
            Line { text: qsTr("The private way: the Navidrome plugins NaviBeat Mixes and AudioMuse-AI make mixes on your own server and send nothing out. They only know songs you already have.") }
            TButton { text: qsTr("About the private way"); onClicked: Qt.openUrlExternally("https://www.navidrome.org/docs/usage/integration/discover-music/") }
            Line { text: qsTr("1. Make an account on listenbrainz.org. It doesn't need your real name.\n2. In Navidrome, open Personal and turn on \"Scrobble to ListenBrainz\" with the token from there.\n3. Enter the ListenBrainz name here. The first playlist comes on a Monday, once it knows enough of what you play.") }
            TField { id: name; Layout.fillWidth: true; placeholderText: qsTr("ListenBrainz name") }
            TCheckBox { id: agreed; Layout.fillWidth: true; text: qsTr("I understand that this is public") }
            Flow {
                Layout.fillWidth: true
                spacing: Theme.spacing
                TButton {
                    text: qsTr("Turn on"); primary: true
                    enabled: Fetch.weekly && agreed.checked && name.text.trim().length > 0
                    onClicked: { Fetch.followWeekly(name.text, sheet.preset); agreed.checked = false; sheet.close() }
                }
                TButton { text: qsTr("Open ListenBrainz"); onClicked: Qt.openUrlExternally("https://listenbrainz.org/") }
            }
            Line { visible: !Fetch.weekly; color: Theme.text; text: qsTr("Your server's Get music service is too old for this. Run server/install.sh there again to update it.") }
        }
    }
}
