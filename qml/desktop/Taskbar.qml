// Taskbar: the desktop's vertical navigation bar. Labels run up the bar in the tall display face;
// a glowing accent line slides to the current entry. Docks left or right (App.taskbarRight,
// also switchable from its right-click menu). Settings and the account sit at the bottom.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: bar
    property int page: 0
    signal navigate(int page)
    implicitWidth: 60
    radius: Theme.radiusLarge
    color: Theme.surface

    // [page index in DesktopShell, label]
    readonly property var entries: [[0, qsTr("Home")], [1, qsTr("Library")], [4, qsTr("Playlists")],
                                    [7, qsTr("Music")], [2, qsTr("Downloads")], [6, qsTr("YouTube")], [5, qsTr("Stats")]]
    readonly property Item current: page === 3 ? settingsEntry
                                   : (rep.count, rep.itemAt(entries.findIndex(e => e[0] === page)))

    component Entry: AbstractButton {
        id: entry
        property bool selected: false
        Layout.fillWidth: true
        implicitHeight: label.implicitWidth + Theme.spacing * 2.2
        contentItem: Item {
            Text {
                id: label
                anchors.centerIn: parent
                rotation: -90   // reads bottom to top, like a book spine
                text: entry.text
                color: entry.selected ? Theme.accent : entry.hovered ? Theme.text : Theme.textMuted
                font.family: Theme.fontFamily
                font.weight: Font.Bold
                font.capitalization: Font.AllUppercase
                font.letterSpacing: 2
                font.pixelSize: Theme.fontSize * 0.95
                Behavior on color { ColorAnimation { duration: Motion.durShort } }
            }
        }
        background: Rectangle {
            anchors { fill: parent; leftMargin: 6; rightMargin: 6; topMargin: 2; bottomMargin: 2 }
            radius: Theme.radiusSmall
            color: entry.selected ? Theme.accent : Theme.surfaceAlt
            opacity: entry.selected ? 0.1 : entry.hovered ? 0.8 : 0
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
            visible: bar.height > 720   // short windows give the space to the entries
            Layout.fillWidth: true
            Layout.preferredHeight: wordmark.implicitWidth
            Text {
                id: wordmark
                anchors.centerIn: parent
                text: "Tympanicz"
                rotation: -90
                color: Theme.accentAlt
                font.family: Theme.displayFamily
                font.capitalization: Font.AllUppercase
                font.letterSpacing: 2
                font.pixelSize: Theme.fontSize * 1.7
            }
        }
        Rectangle { visible: bar.height > 720; Layout.alignment: Qt.AlignHCenter; width: 18; height: 2; radius: 1; color: Theme.border }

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
                        onClicked: bar.navigate(modelData[0])
                    }
                }
            }
        }

        Entry { id: settingsEntry; text: qsTr("Settings"); selected: bar.page === 3; onClicked: bar.navigate(3) }

        // Account: initial in a ring, pink dot while progress is waiting to sync.
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 34; height: 34; radius: 17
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
                width: 9; height: 9; radius: 4.5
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
