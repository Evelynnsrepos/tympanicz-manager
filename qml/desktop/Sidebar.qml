// Sidebar: app title, navigation entries and the server's libraries.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: bar
    property int page: 0
    signal navigate(int page)
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border

    component NavEntry: ItemDelegate {
        id: entry
        property bool current: false
        Layout.fillWidth: true
        contentItem: Text {
            text: entry.text
            color: entry.current ? Theme.accent : Theme.text
            font.pixelSize: Theme.fontSize
            font.bold: entry.current
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: entry.current ? Theme.surfaceAlt : (entry.hovered ? Theme.surfaceAlt : "transparent")
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing * 1.5
        spacing: Theme.spacing / 2

        Text {
            text: "Tympanicz"
            color: Theme.accent
            font.pixelSize: Theme.fontSize * 1.5
            font.bold: true
            Layout.bottomMargin: Theme.spacing
        }
        NavEntry { text: qsTr("Home"); current: bar.page === 0; onClicked: bar.navigate(0) }
        NavEntry { text: qsTr("Playlists"); current: bar.page === 4; onClicked: bar.navigate(4) }
        NavEntry { text: qsTr("Downloads"); current: bar.page === 2; onClicked: bar.navigate(2) }
        NavEntry { text: qsTr("Stats"); current: bar.page === 5; onClicked: bar.navigate(5) }
        NavEntry { text: qsTr("Music"); current: bar.page === 7; onClicked: bar.navigate(7) }
        NavEntry { text: qsTr("YouTube Music"); current: bar.page === 6; onClicked: bar.navigate(6) }
        NavEntry { text: qsTr("Settings"); current: bar.page === 3; onClicked: bar.navigate(3) }

        Text {
            text: qsTr("Libraries")
            color: Theme.textMuted
            font.pixelSize: Theme.fontSize * 0.85
            Layout.topMargin: Theme.spacing * 2
        }
        Repeater {
            model: Abs.libraries
            NavEntry {
                text: modelData.name
                current: bar.page === 1 && Library.libraryId === modelData.id
                onClicked: { Library.libraryId = modelData.id; bar.navigate(1) }
            }
        }
        Item { Layout.fillHeight: true }
        Text {
            Layout.fillWidth: true
            text: Abs.username + (Sync.pendingCount > 0 ? " · " + qsTr("%1 unsynced").arg(Sync.pendingCount) : "")
            color: Theme.textMuted
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSize * 0.85
        }
    }
}
