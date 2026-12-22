// MadeBookRow: one audiobook made on this device, for MakePage's list: cover (click it to change it), how many
// chapters are made, play, make more chapters, and the rest in a menu.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: row
    required property var modelData
    property bool compact: false                 // phones: making more is in the menu only
    signal coverFileRequested(string itemId)
    // Books from before chapters were made one by one don't say how many there are.
    readonly property int count: modelData.chapterCount || 0
    readonly property int made: modelData.nextChapter || 0
    readonly property bool working: AudiobookMaker.current === modelData.itemId
    readonly property string serverId: Downloads.downloads.length >= 0 ? Downloads.serverId(modelData.itemId) : ""
    readonly property real place: Sync.pendingCount >= 0 ? Sync.resumeTime(serverId || modelData.itemId, "") : 0
    function paste() {
        if (!AudiobookMaker.pasteCover(modelData.itemId)) Nav.toast(qsTr("Copy an image first, then paste it here."))
    }

    width: ListView.view.width
    height: 88
    radius: Theme.radiusSmall
    color: Theme.surface
    border.color: Theme.border

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing * 1.5
        Cover {
            Layout.preferredWidth: 64
            Layout.preferredHeight: 64
            source: row.modelData.cover || ""
            fallbackText: row.modelData.title
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Change the cover")
                onClicked: menu.popup()
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text { Layout.fillWidth: true; text: row.modelData.title; color: Theme.text; elide: Text.ElideRight }
            Text {
                Layout.fillWidth: true
                color: Theme.textMuted
                elide: Text.ElideRight
                text: [row.count > 0 && row.made < row.count ? qsTr("%1 of %2 chapters").arg(row.made).arg(row.count) : qsTr("All chapters"),
                       row.place > 0 ? qsTr("%1 of %2").arg(App.formatTime(row.place)).arg(App.formatTime(row.modelData.duration || 0))
                                     : App.formatTime(row.modelData.duration || 0),
                       row.serverId ? qsTr("on Audiobookshelf") : ""].filter(t => t).join(" · ")
            }
            TProgress { Layout.fillWidth: true; Layout.topMargin: 4; visible: row.count > 0; value: row.made / Math.max(1, row.count) }
        }
        TButton {
            visible: !row.compact && !row.modelData.cover
            text: qsTr("Paste cover")
            onClicked: row.paste()
        }
        TButton {
            visible: !row.compact && row.made < row.count
            enabled: !row.working
            text: row.working ? qsTr("Making…") : qsTr("Next chapter")
            onClicked: AudiobookMaker.makeMore(row.modelData.itemId, 1)
        }
        IconButton { iconName: "play"; tip: qsTr("Play"); onClicked: App.playItem(row.modelData.itemId, "") }
        IconButton { iconName: "ellipsis"; tip: qsTr("More"); onClicked: menu.popup() }
    }

    Menu {
        id: menu
        topPadding: Theme.spacing * 0.6
        bottomPadding: Theme.spacing * 0.6
        background: Rectangle {
            implicitWidth: 240
            radius: Theme.radius
            color: Theme.background
            border.color: Theme.border
            Rectangle { anchors.fill: parent; radius: parent.radius; color: Theme.surface }
        }
        ThemedMenuItem { text: qsTr("Paste cover"); iconName: "clipboard-paste"; onTriggered: row.paste() }
        ThemedMenuItem { text: qsTr("Choose cover image…"); iconName: "image"; onTriggered: row.coverFileRequested(row.modelData.itemId) }
        ThemedMenuItem {
            text: qsTr("Make the next chapter")
            iconName: "plus"
            enabled: row.made < row.count
            onTriggered: AudiobookMaker.makeMore(row.modelData.itemId, 1)
        }
        ThemedMenuItem {
            text: qsTr("Make all chapters")
            iconName: "list-plus"
            enabled: row.made < row.count
            onTriggered: AudiobookMaker.makeMore(row.modelData.itemId, 0)
        }
        ThemedMenuItem { text: qsTr("Remove from this device"); iconName: "trash-2"; onTriggered: Downloads.remove(row.modelData.itemId, "") }
    }
}
