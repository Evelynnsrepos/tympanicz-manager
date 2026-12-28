// YouTubeConnect: the YouTube card: which Invidious instance to go through. Used in Settings ›
// Connections and inline on Music › YouTube until an instance is set.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    spacing: Theme.spacing * 0.6
    Heading { level: 3; text: qsTr("YouTube") }
    RowLayout {
        Layout.fillWidth: true
        TField { id: inst; pasteButton: true; Layout.fillWidth: true; text: YouTube.instance; placeholderText: "https://invidious.example.org"; onAccepted: YouTube.instance = text }
        TButton { text: qsTr("Save"); onClicked: YouTube.instance = inst.text }
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Theme.textMuted
        text: qsTr("YouTube has no official music API, so Tympanicz goes through an Invidious instance (a public one or your own). It can be slow or stop working when YouTube changes things.")
    }
}
