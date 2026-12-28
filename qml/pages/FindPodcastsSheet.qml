// FindPodcastsSheet: find a podcast by name or by the address of its feed, and subscribe to it
// (docs/ui/FLOWS.md F9). The user's Audiobookshelf server does the searching.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

TaskSheet {
    id: sheet
    title: qsTr("Find podcasts")
    onOpened: { field.forceActiveFocus(); field.selectAll() }

    ColumnLayout {
        width: parent.width
        spacing: Theme.spacing
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TField {
                id: field
                Layout.fillWidth: true
                placeholderText: qsTr("Name, or link to a feed")
                Accessible.name: placeholderText
                onAccepted: Podcasts.search(text)
            }
            IconButton { iconName: "search"; tip: qsTr("Search"); Accessible.name: tip; enabled: field.text.trim().length > 0; onClicked: Podcasts.search(field.text) }
        }
        Text {
            Layout.fillWidth: true
            visible: text.length > 0
            text: Podcasts.searching ? qsTr("Searching…") : Podcasts.error ? Podcasts.error
                : Podcasts.results.length ? "" : qsTr("Your server looks in Apple's podcast directory. It then fetches new episodes by itself.")
            color: Theme.textMuted
            wrapMode: Text.Wrap
        }
        ListView {
            visible: count > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, Ui.windowHeight * 0.5)
            clip: true
            spacing: Theme.spacing * 0.5
            model: Podcasts.results
            ScrollBar.vertical: ScrollBar {}
            delegate: RowLayout {
                id: row
                required property var modelData
                // `shows` is read so this follows what the server has.
                readonly property string itemId: Podcasts.shows ? Podcasts.showWith(modelData.feedUrl) : ""
                readonly property bool subscribed: itemId.length > 0 && Podcasts.shows[itemId].subscribed === true
                width: ListView.view.width
                spacing: Theme.spacing
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text { Layout.fillWidth: true; text: row.modelData.title; color: Theme.text; elide: Text.ElideRight }
                    Text {
                        Layout.fillWidth: true
                        text: [row.modelData.author, row.modelData.count ? qsTr("%n episode(s)", "", row.modelData.count) : ""].filter(s => s).join(" · ")
                        color: Theme.textMuted
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontSize * 0.85
                    }
                }
                TButton {
                    visible: row.subscribed
                    text: qsTr("Open")
                    onClicked: { sheet.close(); Nav.openItem(row.itemId) }
                }
                TButton {
                    visible: !row.subscribed
                    enabled: Podcasts.subscribing.length === 0
                    text: Podcasts.subscribing === row.modelData.feedUrl ? qsTr("Adding…") : qsTr("Subscribe")
                    onClicked: Podcasts.subscribe(row.modelData.feedUrl, Library.libraryId)
                }
            }
        }
    }
}
