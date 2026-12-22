// Taskbar: the desktop's vertical navigation bar. Labels run up the bar in the tall display face;
// a glowing accent line slides to the current entry. Docks left or right (App.taskbarRight,
// also switchable from its right-click menu). Search sits at the top; Settings and the account
// at the bottom. Library and Music carry a dot while their channel plays; hovering Library, Music
// or Downloads asks the shell for a peek (peekKind, peekY).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: bar
    property int page: 0
    signal navigate(int page)
    // Hover peeks (Peek.qml, placed by the shell): which entry is hovered and where its centre is.
    property string peekKind: ""
    property real peekY: 0
    property bool keepPeek: false       // the pointer is on the peek itself
    readonly property var peekKinds: ({ 1: "library", 7: "music", 2: "downloads" })
    onKeepPeekChanged: if (!keepPeek) peekClose.restart()
    Timer { id: peekOpen; interval: 350; property string kind; property real at
            onTriggered: { bar.peekKind = kind; bar.peekY = at } }
    Timer { id: peekClose; interval: 300; onTriggered: if (!bar.keepPeek && !peekOpen.running) bar.peekKind = "" }
    implicitWidth: 60
    radius: Theme.radiusLarge
    color: Theme.surface

    // [page index in DesktopShell, label]
    // Playlists live in Library, YouTube and Get music in Music (MAP.md §2).
    readonly property var entries: [[0, qsTr("Home")], [1, qsTr("Library")], [7, qsTr("Music")],
                                    [4, qsTr("Create")], [2, qsTr("Downloads")], [5, qsTr("Stats")]]
    readonly property Item current: page === 3 ? settingsEntry
                                   : (rep.count, rep.itemAt(entries.findIndex(e => e[0] === page)))

    component Entry: AbstractButton {
        id: entry
        property bool selected: false
        property string peek: ""
        property bool playing: false     // small dot: this destination's channel is playing
        Layout.fillWidth: true
        implicitHeight: label.implicitWidth + Theme.spacing * (bar.height < 860 ? 1.1 : 2.2)   // short windows: closer, so all fit
        contentItem: Item {
            Text {
                id: label
                anchors.centerIn: parent
                rotation: -90   // reads bottom to top, like a book spine
                text: entry.text
                color: entry.selected ? (Ui.flood ? Theme.accentText : Theme.accent) : entry.hovered ? Theme.text : Theme.textMuted
                font.family: Ui.wide ? Theme.displayFamily : Theme.fontFamily
                font.weight: Ui.wide ? Font.ExtraBold : Font.Bold
                font.capitalization: Font.AllUppercase
                font.letterSpacing: Ui.wide ? 0 : 2
                font.pixelSize: Theme.fontSize * (Ui.wide ? 0.72 : 0.95)
                Behavior on color { ColorAnimation { duration: Motion.durShort } }
            }
        }
        HoverHandler {
            enabled: entry.peek.length > 0
            onHoveredChanged: {
                if (hovered) {
                    peekOpen.kind = entry.peek
                    peekOpen.at = entry.mapToItem(bar, 0, entry.height / 2).y
                    bar.peekKind.length ? peekOpen.triggered() : peekOpen.restart()
                } else {
                    peekOpen.stop()
                    peekClose.restart()
                }
            }
        }
        Rectangle {
            visible: entry.playing
            anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 4 }
            width: 6; height: 6; radius: Ui.pill(6)
            color: Theme.accent
        }
        background: Rectangle {
            anchors { fill: parent; leftMargin: 6; rightMargin: 6; topMargin: 2; bottomMargin: 2 }
            radius: Theme.radiusSmall
            color: entry.selected ? Theme.accent : Theme.surfaceAlt
            opacity: entry.selected ? (Ui.flood ? 1 : 0.1) : entry.hovered ? 0.8 : 0
            Behavior on opacity { NumberAnimation { duration: Motion.durShort } }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: Theme.spacing * 2
        anchors.bottomMargin: Theme.spacing * 1.5
        spacing: Theme.spacing

        // Wordmark slot (the drawn logo goes here later).
        Item {
            visible: bar.height > 920   // short windows give the space to the entries
            Layout.fillWidth: true
            Layout.preferredHeight: wordmark.implicitWidth
            Text {
                id: wordmark
                anchors.centerIn: parent
                text: "Tympanicz"
                rotation: -90
                color: Ui.flood ? Theme.accent : Theme.accentAlt
                font.family: Theme.displayFamily
                font.weight: Ui.wide ? Font.Black : Font.Normal
                font.capitalization: Font.AllUppercase
                font.letterSpacing: Ui.wide ? 0 : 2
                font.pixelSize: Theme.fontSize * (Ui.wide ? 0.9 : 1.7)
            }
        }
        Rectangle { visible: bar.height > 920; Layout.alignment: Qt.AlignHCenter; width: 18; height: 2; radius: 1; color: Theme.border }
        IconButton { Layout.alignment: Qt.AlignHCenter; iconName: "search"; tip: qsTr("Search (Ctrl+F)"); Accessible.name: qsTr("Search"); onClicked: Nav.search() }

        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: nav.implicitHeight
            interactive: contentHeight > height
            clip: true
            ColumnLayout {
                id: nav
                width: flick.width
                spacing: 0
                Repeater {
                    id: rep
                    model: bar.entries
                    Entry {
                        required property var modelData
                        text: modelData[1]
                        selected: bar.page === modelData[0]
                        peek: bar.peekKinds[modelData[0]] || ""
                        playing: (modelData[0] === 1 && Mixer.speech.playing) || (modelData[0] === 7 && Mixer.music.playing)
                        onClicked: { bar.peekKind = ""; bar.navigate(modelData[0]) }
                    }
                }
            }
        }

        Entry { id: settingsEntry; text: qsTr("Settings"); selected: bar.page === 3; onClicked: bar.navigate(3) }

        // Account: initial in a ring, pink dot while progress is waiting to sync.
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 34; height: 34; radius: Ui.pill(34)
            color: "transparent"
            border.color: Theme.accent
            border.width: 1.5
            Text {
                anchors.centerIn: parent
                text: Abs.username.length ? Abs.username[0].toUpperCase() : "·"
                color: Theme.accent
                font.family: Theme.displayFamily
                font.pixelSize: Theme.fontSize * 1.3
            }
            Rectangle {
                visible: Sync.pendingCount > 0
                anchors { top: parent.top; right: parent.right }
                width: 9; height: 9; radius: Ui.pill(9)
                color: Theme.accentAlt
            }
            HoverHandler { id: who }
            ToolTip.visible: who.hovered
            ToolTip.text: Abs.username + (Sync.pendingCount > 0 ? " · " + qsTr("%1 unsynced").arg(Sync.pendingCount) : "")
        }
    }

    // Selection line on the outer edge; slides between entries.
    Rectangle {
        id: line
        readonly property real topY: {
            flick.contentY; flick.height; bar.height   // re-evaluate when anything moves
            return bar.current ? bar.current.mapToItem(bar, 0, 0).y : 0
        }
        visible: bar.current !== null
        x: App.taskbarRight ? bar.width - width - 3 : 3
        y: topY + Theme.spacing
        width: 3
        height: bar.current ? bar.current.height - Theme.spacing * 2 : 0
        radius: 1.5
        color: Theme.accent
        layer.enabled: Theme.glow > 0
        layer.effect: GlowEffect {}
        Behavior on y { NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }
        Behavior on height { NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: dockMenu.popup()
    }
    Menu {
        id: dockMenu
        MenuItem { text: qsTr("Dock on the left"); checkable: true; checked: !App.taskbarRight; onTriggered: App.taskbarRight = false }
        MenuItem { text: qsTr("Dock on the right"); checkable: true; checked: App.taskbarRight; onTriggered: App.taskbarRight = true }
    }
}
