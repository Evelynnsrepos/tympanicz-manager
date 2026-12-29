// ItemDialog: details for one book or podcast: description, play, download (all or a part)/remove,
// the chapters as a playlist (ChapterList), and for podcasts subscribing and the episodes (EpisodeList). A sheet that rises from
// the bottom edge (UI-PLAN §4), full width on phones.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Popup {
    id: dlg
    parent: Overlay.overlay
    readonly property bool phone: Ui.mobileShell
    width: phone ? parent.width : Math.min(parent.width - 40, 960)
    height: Math.min(parent.height - (phone ? Theme.spacing * 3 + Ui.safe.top : 40), phone ? 900 : 700)
    x: (parent.width - width) / 2
    // Rises by a 0..1 factor (like TaskSheet) so y keeps following the size.
    property real rise: 1
    y: parent.height - height * (Motion.reduce ? 1 : rise)
    modal: true
    padding: Theme.spacing * (phone ? 1.5 : 3)
    leftPadding: padding + (phone ? Ui.safe.left : 0)
    rightPadding: padding + (phone ? Ui.safe.right : 0)
    bottomPadding: padding + (phone ? Ui.safe.bottom : 0)
    enter: Transition { NumberAnimation { property: Motion.reduce ? "opacity" : "rise"; from: 0; to: 1; duration: Motion.durMedium; easing.type: Motion.ease } }
    exit: Transition { NumberAnimation { property: Motion.reduce ? "opacity" : "rise"; to: 0; duration: Motion.durMedium; easing.type: Motion.easeIn } }
    Overlay.modal: Rectangle { color: Theme.background; opacity: 0.6 }
    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.background   // opaque base under the translucent surface
        border.color: Theme.border
        Rectangle { anchors.fill: parent; radius: parent.radius; color: Theme.surface }
        Rectangle {   // square bottom corners: the sheet sits on the window edge
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: parent.radius
            color: Theme.background
            Rectangle { anchors.fill: parent; color: Theme.surface }
        }
    }

    property string itemId: ""
    property var item: null
    readonly property var meta: item ? item.media.metadata : ({})
    readonly property bool isPodcast: item ? item.mediaType === "podcast" : false
    property int downloadsRevision: 0   // bumped to re-evaluate isDownloaded bindings

    // Phones: the chapters come first, the less common buttons and the description are behind "More".
    property bool more: false
    readonly property bool brief: phone && !more && chapters.visible

    function open(id) {
        more = false
        itemId = id
        const here = Downloads.offlineItem(id)   // at once, and without a connection
        item = here.id ? here : null
        if (!id.startsWith("tts_")) Abs.fetchItem(id)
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
    readonly property int files: chapters.book.files || 0
    onFilesChanged: if (visible && item) Abs.fetchItem(itemId)   // another device has made one more chapter
    readonly property real length: item ? item.media.duration || 0 : 0
    readonly property var parts: downloadsRevision >= 0 && itemId ? Downloads.parts(itemId, "") : []   // [{from, to}] when only some of it is here
    function entry(ep, title) {
        return { itemId: itemId, episodeId: ep, title: title || meta.title || "", author: meta.authorName || meta.author || meta.title || "" }
    }
    function downloaded(ep) { return downloadsRevision >= 0 && Downloads.isDownloaded(itemId, ep) }
    function queued(ep) { return downloadsRevision >= 0 && Downloads.isQueued(itemId, ep) }

    BusyIndicator { anchors.centerIn: parent; running: dlg.item === null && dlg.visible }

    // Phones: no edge to tap outside, so the sheet has its own close.
    IconButton {
        z: 2
        visible: dlg.phone
        anchors { right: parent.right; top: parent.top }
        iconName: "chevron-down"; tip: qsTr("Close"); Accessible.name: tip
        onClicked: dlg.close()
    }

    // Two columns (cover and actions | text) on wide windows and phones held sideways; on upright phones one. Phones scroll it all.
    Flickable {
        id: flick
        anchors.fill: parent
        visible: dlg.item !== null
        interactive: dlg.phone
        clip: dlg.phone
        contentHeight: grid.height
        boundsBehavior: Flickable.StopAtBounds
        GridLayout {
            id: grid
            width: flick.width
            height: dlg.phone ? implicitHeight : flick.height
            columns: dlg.phone && !Ui.low ? 1 : 2
            columnSpacing: Theme.spacing * 3
            rowSpacing: Theme.spacing * 1.5

            ColumnLayout {
                Layout.preferredWidth: Ui.low ? flick.width * 0.36 : dlg.phone ? -1 : 260
                Layout.fillWidth: dlg.phone && !Ui.low
                Layout.alignment: Qt.AlignTop
                spacing: Theme.spacing
                Cover { readonly property real side: dlg.phone ? 140 : Math.min(260, dlg.height * 0.3)
                        Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: side; Layout.preferredHeight: side; source: Abs.online && !dlg.itemId.startsWith("tts_") ? Abs.coverUrl(dlg.itemId) : Downloads.coverOf(dlg.itemId); fallbackText: dlg.meta.title || "" }
                TButton {
                    readonly property var ebook: dlg.item && dlg.item.media.ebookFile ? dlg.item.media.ebookFile : null
                    Layout.fillWidth: true
                    primary: !dlg.item || (dlg.item.media.tracks || []).length === 0
                    visible: ebook !== null
                    text: qsTr("Read")
                    onClicked: { Reader.openItem(dlg.itemId, dlg.meta.title || "", ebook.ebookFormat || "epub"); dlg.close() }
                }
                TButton {
                    // EPUBs make audiobooks from the reader; PDFs through Read4U, from here.
                    Layout.fillWidth: true
                    visible: !dlg.brief && !!dlg.item && !!dlg.item.media.ebookFile && dlg.item.media.ebookFile.ebookFormat === "pdf"
                    text: qsTr("Make audiobook…")
                    onClicked: { audiobookDialog.book = { itemId: dlg.itemId, title: dlg.meta.title || "", format: "pdf" }; audiobookDialog.open() }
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
                    visible: !dlg.isPodcast && !dlg.brief && Abs.online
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
                    visible: !dlg.isPodcast && !dlg.brief
                    TButton { Layout.fillWidth: true; text: qsTr("Play next"); onClicked: App.playNext(dlg.entry("")) }
                    TButton { Layout.fillWidth: true; text: qsTr("Add to queue"); onClicked: App.addToQueue(dlg.entry("")) }
                }
                TButton {
                    readonly property bool done: Sync.pendingCount >= 0 && dlg.itemId.length > 0 && App.isFinished(dlg.itemId, "")
                    Layout.fillWidth: true
                    visible: !dlg.isPodcast && !dlg.brief
                    text: done ? qsTr("Mark as not finished") : qsTr("Mark as finished")
                    onClicked: App.setFinished({ itemId: dlg.itemId, duration: dlg.length }, !done)
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: !dlg.isPodcast
                    TButton {
                        Layout.fillWidth: true
                        text: dlg.downloaded("") ? qsTr("Remove download") : dlg.queued("") ? qsTr("Cancel download")
                            : dlg.parts.length > 0 ? qsTr("Download the rest") : qsTr("Download")
                        onClicked: dlg.downloaded("") ? Downloads.remove(dlg.itemId, "") : dlg.queued("") ? Downloads.cancel(dlg.itemId, "")
                                                      : Downloads.download(dlg.itemId, "", dlg.meta.title || "")
                    }
                    IconButton { visible: dlg.parts.length > 0; iconName: "trash-2"; tip: qsTr("Remove download"); Accessible.name: tip; onClicked: Downloads.remove(dlg.itemId, "") }
                    TButton { visible: dlg.brief; text: qsTr("More…"); onClicked: dlg.more = true }
                }
                TButton {
                    Layout.fillWidth: true
                    visible: !dlg.isPodcast && !dlg.brief && !dlg.downloaded("") && dlg.length > 3600
                    enabled: !dlg.queued("")
                    text: qsTr("Download part…")
                    onClicked: partMenu.show()
                    DownloadPartMenu { id: partMenu; itemId: dlg.itemId; bookTitle: dlg.meta.title || ""; length: dlg.length; chapters: dlg.item ? dlg.item.media.chapters || [] : [] }
                }
                Text {
                    Layout.fillWidth: true
                    visible: dlg.parts.length > 0 && !chapters.visible   // the chapters say it themselves
                    text: qsTr("On this device: %1").arg(dlg.parts.map(p => App.formatTime(p.from) + " – " + App.formatTime(p.to)).join(", "))
                    color: Theme.textMuted
                    wrapMode: Text.Wrap
                }
                TButton {
                    readonly property bool on: (Podcasts.shows[dlg.itemId] || {}).subscribed === true
                    Layout.fillWidth: true
                    visible: dlg.isPodcast && Podcasts.canManage && !!dlg.meta.feedUrl
                    primary: !on
                    text: on ? qsTr("Unsubscribe") : qsTr("Subscribe")
                    onClicked: Podcasts.setSubscribed(dlg.itemId, !on)
                }
                TCheckBox {
                    visible: dlg.isPodcast
                    text: qsTr("Keep new episodes on this device")
                    checked: dlg.visible && Podcasts.keepsNew(dlg.itemId)
                    onToggled: Podcasts.setKeepsNew(dlg.itemId, checked)
                }
                TButton {
                    Layout.fillWidth: true
                    visible: dlg.isPodcast
                    text: qsTr("Download unheard episodes")
                    onClicked: { Downloads.downloadEpisodes(dlg.itemId, true); Nav.toast(qsTr("Downloading %1").arg(dlg.meta.title || "")) }
                }
                TButton {
                    Layout.fillWidth: true
                    visible: dlg.isPodcast
                    text: qsTr("Download all episodes")
                    onClicked: { Downloads.downloadEpisodes(dlg.itemId, false); Nav.toast(qsTr("Downloading %1").arg(dlg.meta.title || "")) }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: !dlg.phone
                Layout.alignment: Qt.AlignTop
                Layout.rightMargin: Ui.low ? Ui.touchMin : 0   // the close arrow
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
                    id: about
                    Layout.fillWidth: true
                    readonly property bool listed: dlg.isPodcast || chapters.visible
                    visible: aboutText.text.length > 0 && !dlg.brief
                    Layout.preferredHeight: listed ? Math.min(120, aboutText.implicitHeight) : -1
                    Layout.fillHeight: !listed && !dlg.phone
                    clip: true
                    Text {
                        id: aboutText
                        width: about.availableWidth
                        text: dlg.meta.description || ""
                        textFormat: Text.StyledText
                        color: Theme.text
                        wrapMode: Text.Wrap
                    }
                }
                ChapterList {
                    id: chapters
                    Layout.fillWidth: true
                    Layout.fillHeight: !dlg.phone
                    visible: !dlg.isPodcast && rows.length > 0
                    scrolls: !dlg.phone
                    itemId: dlg.itemId
                    title: dlg.meta.title || ""
                    item: dlg.item
                    book: !dlg.isPodcast && SharedBooks.books.length >= 0 && dlg.itemId ? SharedBooks.book(dlg.itemId) : ({})
                    onPlayed: dlg.close()
                }
                EpisodeList {
                    Layout.fillWidth: true
                    Layout.fillHeight: !dlg.phone
                    visible: dlg.isPodcast
                    scrolls: !dlg.phone
                    item: dlg.isPodcast ? dlg.item : null
                    onPlayed: dlg.close()
                }
            }
        }
    }
    AudiobookDialog { id: audiobookDialog }
}
