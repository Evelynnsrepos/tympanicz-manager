// MadeBookRow: one audiobook made on this device, for MakePage's list: cover and title (click for
// the chapters), how many are made, play, make more chapters, pause, resume, and the rest in a menu.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: row
    required property var modelData
    property bool compact: false                 // phones: making more is in the menu only
    signal coverFileRequested(string itemId)
    signal chaptersRequested(string itemId)
    // Books from before chapters were made one by one don't say how many there are.
    readonly property int count: modelData.chapterCount || 0
    readonly property int made: (modelData.nextChapter || 0) - (modelData.skipped || []).length
    readonly property bool remake: (modelData.remake || 0) > 0   // a new version of it is begun
    readonly property bool working: (AudiobookMaker.queue[modelData.itemId] || []).length > 0 || current
    readonly property bool current: AudiobookMaker.busy && AudiobookMaker.current === modelData.itemId
    readonly property bool stopped: !working && (remake || (modelData.wanted || []).length > 0)
    readonly property string serverId: Downloads.downloads.length >= 0 ? Downloads.serverId(modelData.itemId) : ""
    readonly property real place: Sync.pendingCount >= 0 ? Sync.resumeTime(serverId || modelData.itemId, "") : 0
    function paste() {
        if (!AudiobookMaker.pasteCover(modelData.itemId)) Nav.toast(qsTr("Copy an image first, then paste it here."))
    }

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
                Accessible.name: row.count > 0 ? qsTr("Chapters…") : qsTr("More")
                onClicked: row.count > 0 ? row.chaptersRequested(row.modelData.itemId) : menu.popup()
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            TapHandler { enabled: row.count > 0; onTapped: row.chaptersRequested(row.modelData.itemId) }
            HoverHandler { enabled: row.count > 0; cursorShape: Qt.PointingHandCursor }
            Text { Layout.fillWidth: true; text: row.modelData.title; color: Theme.text; elide: Text.ElideRight }
            Text {
                Layout.fillWidth: true
                color: Theme.textMuted
                elide: Text.ElideRight
                text: [row.current ? AudiobookMaker.making < 0 ? qsTr("Making a new version, %1%").arg(Math.floor(AudiobookMaker.progress * 100))
                                                  : qsTr("Making chapter %1, %2%").arg(AudiobookMaker.making + 1).arg(Math.floor(AudiobookMaker.chapterProgress * 100))
                                   : row.working ? qsTr("Waiting") : row.stopped ? row.remake ? qsTr("New version paused") : qsTr("Paused") : "", row.count > 0 && row.made < row.count ? qsTr("%1 of %2 chapters").arg(row.made).arg(row.count) : qsTr("All chapters"),
                       row.place > 0 ? qsTr("%1 of %2").arg(App.formatTime(row.place)).arg(App.formatTime(row.modelData.duration || 0))
                                     : App.formatTime(row.modelData.duration || 0),
                       row.serverId ? qsTr("on Audiobookshelf") : ""].filter(t => t).join(" · ")
            }
            TProgress { Layout.fillWidth: true; Layout.topMargin: 4; visible: row.count > 0; value: row.current && AudiobookMaker.making < 0 ? AudiobookMaker.progress : (row.made + (row.current ? AudiobookMaker.chapterProgress : 0)) / Math.max(1, row.count) }
        }
        TButton {
            visible: !row.compact && !row.modelData.cover
            text: qsTr("Paste cover")
            onClicked: row.paste()
        }
        TButton {
            visible: !row.compact && row.count > 0
            text: qsTr("Chapters…")
            onClicked: row.chaptersRequested(row.modelData.itemId)
        }
        TButton {
            visible: row.working || row.stopped
            primary: row.stopped
            enabled: row.working || !row.remake || !AudiobookMaker.busy   // a new version doesn't wait in line
            text: row.working ? qsTr("Pause") : qsTr("Resume")
            onClicked: row.working ? AudiobookMaker.pause(row.modelData.itemId) : AudiobookMaker.goOn(row.modelData.itemId)
        }
        IconButton { visible: row.made > 0 || row.count === 0; iconName: "play"; tip: qsTr("Play"); onClicked: App.playItem(row.modelData.itemId, "") }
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
            text: qsTr("Chapters…")
            iconName: "list-music"
            enabled: row.count > 0
            onTriggered: row.chaptersRequested(row.modelData.itemId)
        }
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
