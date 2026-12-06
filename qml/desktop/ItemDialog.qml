// ItemDialog: details for one book or podcast: description, play, download/remove,
// chapter count, and for podcasts a playable/downloadable episode list.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent.width - 40, 900)
    height: Math.min(parent.height - 40, 640)
    modal: true
    padding: Theme.spacing * 3
    background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }

    property string itemId: ""
    property var item: null
    readonly property var meta: item ? item.media.metadata : ({})
    readonly property bool isPodcast: item ? item.mediaType === "podcast" : false
    property int downloadsRevision: 0   // bumped to re-evaluate isDownloaded bindings

    function open(id) {
        itemId = id
        item = null
        Abs.fetchItem(id)
        visible = true
    }
    Connections {
        target: Abs
        function onItemLoaded(data) { if (data.id === dlg.itemId) dlg.item = data }
    }
    Connections {
        target: Downloads
        function onDownloadsChanged() { dlg.downloadsRevision++ }
        function onQueueChanged() { dlg.downloadsRevision++ }
    }
    function entry(ep, title) {
        return { itemId: itemId, episodeId: ep, title: title || meta.title || "", author: meta.authorName || meta.author || meta.title || "" }
    }
    function downloaded(ep) { return downloadsRevision >= 0 && Downloads.isDownloaded(itemId, ep) }
    function queued(ep) { return downloadsRevision >= 0 && Downloads.isQueued(itemId, ep) }

    BusyIndicator { anchors.centerIn: parent; running: dlg.item === null && dlg.visible }

    RowLayout {
        anchors.fill: parent
        spacing: Theme.spacing * 3
        visible: dlg.item !== null

        ColumnLayout {
            Layout.preferredWidth: 260
            Layout.alignment: Qt.AlignTop
            spacing: Theme.spacing
            Cover { Layout.preferredWidth: 260; Layout.preferredHeight: 260; source: Abs.coverUrl(dlg.itemId); fallbackText: dlg.meta.title || "" }
            TButton {
                readonly property var ebook: dlg.item && dlg.item.media.ebookFile ? dlg.item.media.ebookFile : null
                Layout.fillWidth: true
                primary: !dlg.item || (dlg.item.media.tracks || []).length === 0
                visible: ebook !== null
                text: qsTr("Read")
                onClicked: { Reader.openItem(dlg.itemId, dlg.meta.title || "", ebook.ebookFormat || "epub"); dlg.close() }
            }
            TButton {
                Layout.fillWidth: true
                primary: true
                visible: !dlg.isPodcast && (dlg.item ? (dlg.item.media.tracks || []).length > 0 || dlg.item.media.numTracks > 0 : true)
                text: qsTr("Play")
                onClicked: { App.playItem(dlg.itemId, ""); dlg.close() }
            }
            TButton {
                Layout.fillWidth: true
                visible: !dlg.isPodcast && Abs.online
                text: qsTr("Add to playlist…")
                onClicked: { Abs.fetchPlaylists(); playlistMenu.popup() }
                Menu {
                    id: playlistMenu
                    Repeater {
                        model: Abs.playlists
                        MenuItem { required property var modelData; text: modelData.name; onTriggered: Abs.addToPlaylist(modelData.id, dlg.itemId, "") }
                    }
                    MenuItem {
                        text: qsTr("New playlist with this")
                        onTriggered: Abs.createPlaylist(dlg.meta.title || qsTr("New playlist"), dlg.item.libraryId, dlg.itemId, "")
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: !dlg.isPodcast
                TButton { Layout.fillWidth: true; text: qsTr("Play next"); onClicked: App.playNext(dlg.entry("")) }
                TButton { Layout.fillWidth: true; text: qsTr("Add to queue"); onClicked: App.addToQueue(dlg.entry("")) }
            }
            TButton {
                Layout.fillWidth: true
                visible: !dlg.isPodcast
                text: dlg.downloaded("") ? qsTr("Remove download") : dlg.queued("") ? qsTr("Downloading…") : qsTr("Download")
                enabled: !dlg.queued("")
                onClicked: dlg.downloaded("") ? Downloads.remove(dlg.itemId, "") : Downloads.download(dlg.itemId, "")
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacing
            Heading { Layout.fillWidth: true; text: dlg.meta.title || ""; font.pixelSize: Theme.fontSize * 2.6; wrapMode: Text.Wrap; maximumLineCount: 3 }
            Text { Layout.fillWidth: true; text: dlg.meta.authorName || dlg.meta.author || ""; color: Theme.accent; wrapMode: Text.Wrap }
            Text {
                Layout.fillWidth: true
                visible: text.length > 0
                text: [dlg.meta.seriesName, dlg.meta.narratorName ? qsTr("Narrated by %1").arg(dlg.meta.narratorName) : ""]
                      .filter(s => s).join(" · ")
                color: Theme.textMuted
                wrapMode: Text.Wrap
            }
            Text {
                visible: !dlg.isPodcast && dlg.item !== null
                text: dlg.item ? qsTr("%1 · %2 chapters").arg(App.formatTime(dlg.item.media.duration || 0))
                                                        .arg((dlg.item.media.chapters || []).length) : ""
                color: Theme.textMuted
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: dlg.isPodcast ? 120 : -1
                Layout.fillHeight: !dlg.isPodcast
                clip: true
                Text {
                    width: dlg.availableWidth - 300
                    text: dlg.meta.description || ""
                    textFormat: Text.StyledText
                    color: Theme.text
                    wrapMode: Text.Wrap
                }
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: dlg.isPodcast
                clip: true
                spacing: 2
                model: dlg.isPodcast ? dlg.item.media.episodes : []
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    required property var modelData
                    width: ListView.view.width
                    Text { Layout.fillWidth: true; text: modelData.title; color: Theme.text; elide: Text.ElideRight }
                    IconButton { iconName: "play"; onClicked: { App.playItem(dlg.itemId, modelData.id); dlg.close() } }
                    IconButton { iconName: "plus"; tip: qsTr("Add to queue"); onClicked: App.addToQueue(dlg.entry(modelData.id, modelData.title)) }
                    IconButton {
                        iconName: dlg.downloaded(modelData.id) ? "x" : "download"
                        tip: dlg.downloaded(modelData.id) ? qsTr("Remove download") : qsTr("Download")
                        enabled: !dlg.queued(modelData.id)
                        onClicked: dlg.downloaded(modelData.id) ? Downloads.remove(dlg.itemId, modelData.id)
                                                                : Downloads.download(dlg.itemId, modelData.id)
                    }
                }
            }
        }
    }
}
