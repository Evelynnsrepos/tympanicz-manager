// WrappedView: the yearly wrapped (docs/ui/FLOWS.md F22): one card at a time over the whole window, stepped through
// by tap, swipe, arrow keys or buttons, and what can be done with them: save, copy, share, or make the top songs a playlist.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Tympanicz

Popup {
    id: view
    readonly property var s: Wrapped.stats
    readonly property bool android: Qt.platform.os === "android"
    readonly property var kinds: s.seconds === undefined || s.seconds < 60 ? []
        : ["total", s.books.length ? "books" : "", s.shows.length ? "shows" : "", s.songs.length ? "songs" : "", s.artists.length ? "artists" : "",
           s.days ? "time" : "", s.mood ? "mood" : "", "summary"].filter(k => k)
    property int at: 0
    property bool working: false          // pictures are being made
    parent: Overlay.overlay
    width: parent.width
    height: parent.height
    modal: true
    focus: true
    leftPadding: Ui.margin + Ui.safe.left
    rightPadding: Ui.margin + Ui.safe.right
    topPadding: Ui.margin + Ui.safe.top
    bottomPadding: Ui.margin + Ui.safe.bottom
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: Theme.background }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.durShort } }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Motion.durShort } }
    onKindsChanged: at = 0
    onClosed: { waiter.stop(); working = false }

    function step(by) { if (!working) at = Math.max(0, Math.min(kinds.length - 1, at + by)) }
    function fileName(i) { return "tympanicz-%1-%2-%3.png".arg(Wrapped.year).arg(i + 1).arg(kinds[i]) }
    // Makes pictures of the cards from `first` to `last`, one after the other; each(image, name) returns whether to go on.
    function pictures(first, last, each, done) {
        const back = at
        working = true
        const next = i => {
            if (i > last) { at = back; working = false; done(); return }
            at = i
            waiter.wait(() => {
                const size = Qt.size(card.width / Screen.devicePixelRatio, card.height / Screen.devicePixelRatio)
                const asked = card.item.grabToImage(result => {
                    if (!view.opened) return
                    if (each(result.image, fileName(i))) next(i + 1)
                    else { at = back; working = false; Nav.toast(qsTr("Could not save the picture.")) }
                }, size)
                if (!asked) { at = back; working = false; Nav.toast(qsTr("Could not save the picture.")) }
            })
        }
        next(first)
    }
    function shareCards(first, last) {
        pictures(first, last, (image, name) => { Wrapped.addToShare(image, name); return true }, () => Wrapped.share())
    }
    Timer {   // until the card is laid out and its covers have loaded (or for 10 s, then without them)
        id: waiter
        property var then
        property int rounds: 0
        function wait(f) { then = f; rounds = 0; restart() }
        interval: 200
        repeat: true
        onTriggered: if ((card.item && card.item.ready) || ++rounds > 50) { stop(); then() }
    }
    FileDialog {
        id: fileDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: "png"
        nameFilters: [qsTr("Pictures (*.png)")]
        onAccepted: view.pictures(view.at, view.at, image => Wrapped.save(image, selectedFile), () => Nav.toast(qsTr("Picture saved.")))
    }
    FolderDialog {
        id: folderDialog
        title: qsTr("Folder for the pictures")
        onAccepted: view.pictures(0, view.kinds.length - 1, (image, name) => Wrapped.saveInto(image, selectedFolder, name),
                                  () => Nav.toast(qsTr("%1 pictures saved.").arg(view.kinds.length)))
    }

    contentItem: FocusScope {
        focus: true
        Keys.onLeftPressed: view.step(-1)
        Keys.onRightPressed: view.step(1)
        Keys.onSpacePressed: view.step(1)

        // Which card this is, and the years.
        Item {
            id: top
            width: parent.width
            height: year.height
            IconButton { id: close; anchors { right: parent.right; verticalCenter: parent.verticalCenter } iconName: "x"; tip: qsTr("Close"); Accessible.name: tip; onClicked: view.close() }
            TComboBox {
                id: year
                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                width: Math.min(130, parent.width / 3)
                enabled: !view.working
                model: Wrapped.years
                currentIndex: Wrapped.years.indexOf(Wrapped.year)
                Accessible.name: qsTr("Year")
                onActivated: (i) => Wrapped.open(Wrapped.years[i])
            }
        }
        Row {
            id: marks
            // Held sideways the card has the whole height; years and marks stand on its left, the buttons on its right.
            anchors { top: top.bottom; topMargin: Theme.spacing }
            x: Ui.low ? 0 : (parent.width - width) / 2
            width: Ui.low ? year.width : Math.min(parent.width, 420)
            spacing: Theme.spacing * 0.5
            Repeater {
                model: view.kinds.length
                Rectangle {
                    required property int index
                    width: (marks.width + marks.spacing) / view.kinds.length - marks.spacing
                    height: Theme.spacing * 0.5
                    radius: Ui.pill(height)
                    color: index <= view.at ? Theme.accent : Theme.border
                }
            }
        }

        Item {
            id: stage
            anchors { top: Ui.low ? parent.top : marks.bottom; bottom: Ui.low ? parent.bottom : note.text.length ? note.top : buttons.top; left: parent.left; right: parent.right
                      topMargin: Ui.low ? 0 : Theme.spacing; bottomMargin: Ui.low ? 0 : Theme.spacing }
            readonly property real fit: Math.min(width / 1080, height / 1920)
            Item {
                id: frame
                anchors.centerIn: parent
                width: 1080 * stage.fit
                height: 1920 * stage.fit
                clip: true
                Loader {
                    id: card
                    active: view.visible && view.kinds.length > 0
                    width: 1080
                    height: 1920
                    transformOrigin: Item.TopLeft
                    scale: stage.fit
                    sourceComponent: WrappedCard { kind: view.kinds[view.at] || "total"; index: view.at; stats: view.s; year: Wrapped.year }
                }
                TapHandler { onTapped: (point) => view.step(point.position.x < frame.width / 3 ? -1 : 1) }
                DragHandler {
                    target: null
                    onActiveChanged: if (!active && Math.abs(activeTranslation.x) > 40) view.step(activeTranslation.x < 0 ? 1 : -1)
                }
            }
            IconButton {
                visible: Ui.windowClass !== "compact" && view.at > 0
                anchors { right: frame.left; rightMargin: Theme.spacing * 2; verticalCenter: parent.verticalCenter }
                iconName: "chevron-left"; iconSize: 28; tip: qsTr("Back"); Accessible.name: tip
                onClicked: view.step(-1)
            }
            IconButton {
                visible: Ui.windowClass !== "compact" && view.at < view.kinds.length - 1
                anchors { left: frame.right; leftMargin: Theme.spacing * 2; verticalCenter: parent.verticalCenter }
                iconName: "chevron-right"; iconSize: 28; tip: qsTr("Next"); Accessible.name: tip
                onClicked: view.step(1)
            }
            StateView {
                anchors.fill: parent
                mode: view.kinds.length > 0 ? "" : Wrapped.loading ? "loading" : Wrapped.incomplete ? "offline" : "empty"
                rows: true
                text: mode === "offline" ? qsTr("Your server could not be reached.") : qsTr("Nothing was played in %1.").arg(Wrapped.year)
                actionText: mode === "offline" ? qsTr("Try again") : ""
                onActed: Wrapped.open(Wrapped.year)
            }
        }

        // What the numbers leave out. Only here, not in the pictures.
        Text {
            id: note
            anchors { bottom: Ui.low ? parent.bottom : buttons.top; bottomMargin: Ui.low ? 0 : Theme.spacing }
            width: Ui.low ? parent.width * 0.25 : parent.width
            horizontalAlignment: Ui.low ? Text.AlignLeft : Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Theme.textMuted
            font.pixelSize: Theme.fontSize * 0.85
            text: view.kinds.length === 0 ? ""
                : Wrapped.incomplete ? qsTr("One of your servers didn't answer, so something may be missing.")
                : view.s.undated > 60 && ["time", "mood"].includes(view.kinds[view.at]) ? qsTr("Without some of your music: the music server doesn't say when it was played.") : ""
        }
        Flow {
            id: buttons
            visible: view.kinds.length > 0
            enabled: !view.working
            anchors.bottom: parent.bottom
            x: (parent.width - width) / (Ui.low ? 1 : 2)
            width: Ui.low ? widest : Math.min(parent.width, all)
            readonly property real widest: visibleChildren.reduce((w, b) => Math.max(w, b.width), 0)
            spacing: Theme.spacing
            readonly property real all: visibleChildren.reduce((w, b) => w + b.width + spacing, 0)
            TButton {
                visible: view.android
                primary: true
                text: qsTr("Share")
                onClicked: view.shareCards(view.at, view.at)
            }
            TButton { visible: view.android; text: qsTr("Share all"); onClicked: view.shareCards(0, view.kinds.length - 1) }
            TButton {
                primary: !view.android
                iconName: "download"
                text: qsTr("Save")
                onClicked: { fileDialog.selectedFile = fileDialog.currentFolder + "/" + view.fileName(view.at); fileDialog.open() }
            }
            TButton { visible: !view.android; text: qsTr("Save all"); onClicked: folderDialog.open() }
            TButton {
                visible: !view.android
                text: qsTr("Copy")
                onClicked: view.pictures(view.at, view.at, image => { Wrapped.copy(image); return true }, () => Nav.toast(qsTr("Picture copied.")))
            }
            TButton {
                visible: view.kinds[view.at] === "songs"
                iconName: "list-plus"
                text: qsTr("Make a playlist")
                onClicked: {
                    const id = Mixes.create(qsTr("My top songs %1").arg(Wrapped.year), view.s.songs)
                    Nav.toast(qsTr("Playlist made."), qsTr("Open"), () => { view.close(); Nav.openMix(id) })
                }
            }
        }
    }
}
