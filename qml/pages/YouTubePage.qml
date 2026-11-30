// YouTubePage: search YouTube (through your Invidious instance) and play, queue or shuffle results.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        Text { text: qsTr("YouTube Music"); color: Theme.text; font.pixelSize: Theme.fontSize * 1.5; font.bold: true }
        RowLayout {
            Layout.fillWidth: true
            Text { text: qsTr("Invidious instance"); color: Theme.textMuted }
            TField { id: inst; Layout.fillWidth: true; text: YouTube.instance; placeholderText: "https://invidious.example.org"; onAccepted: YouTube.instance = text }
            TButton { text: qsTr("Save"); onClicked: YouTube.instance = inst.text }
        }
        Text {
            visible: YouTube.instance.length === 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("YouTube has no official music API, so Tympanicz goes through an Invidious instance (a public one or your own). It can be slow or stop working when YouTube changes things.")
        }
        RowLayout {
            Layout.fillWidth: true
            TField { id: query; Layout.fillWidth: true; placeholderText: qsTr("Search songs, artists, albums"); onAccepted: YouTube.search(text) }
            TButton { text: qsTr("Search"); primary: true; enabled: query.text.length > 0 && !YouTube.busy; onClicked: YouTube.search(query.text) }
            TButton {
                text: qsTr("▶ Play all")
                enabled: YouTube.results.length > 0
                onClicked: { Queue.shuffle = false; App.playList(YouTube.results, 0) }
            }
        }
        Text { visible: YouTube.error.length > 0; text: YouTube.error; color: Theme.textMuted }
        BusyIndicator { visible: YouTube.busy; running: visible; Layout.alignment: Qt.AlignHCenter }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            model: YouTube.results
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width
                onClicked: App.playList(YouTube.results, index)
                contentItem: RowLayout {
                    spacing: Theme.spacing
                    Cover { Layout.preferredWidth: 72; Layout.preferredHeight: 40; source: row.modelData.cover; fallbackText: row.modelData.title }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.fillWidth: true; text: row.modelData.title; color: Theme.text; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: row.modelData.author + " · " + App.formatTime(row.modelData.duration); color: Theme.textMuted; elide: Text.ElideRight }
                    }
                    IconButton { glyph: "⤵"; tip: qsTr("Play next"); onClicked: Queue.playNext(row.modelData) }
                    IconButton { glyph: "+"; tip: qsTr("Add to queue"); onClicked: Queue.add(row.modelData) }
                }
                background: Rectangle { radius: Theme.radiusSmall; color: row.hovered ? Theme.surfaceAlt : "transparent" }
            }
        }
    }
}
