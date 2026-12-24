// Banner: one global condition at a time, as a pill at the top centre (docs/ui/INPUT.md §5).
// On phones it is a short pill in the top-right corner, clear of the left-aligned page title.
// Priority, highest first: a login that can't be saved and a download error (both for a while), offline, syncing N changes, back online (which
// shows for a few seconds). Lives in Main.qml over both shells.
// shortcut: no "server needs sign-in" line yet; AbsClient has no such state (a 401 after a failed
// refresh logs out and shows the login page). Add it once it reports that state.
import QtQuick
import Tympanicz

Rectangle {
    id: banner
    readonly property bool offline: !Abs.online && Abs.serverUrl.length > 0
    readonly property bool compact: Ui.windowClass === "compact"
    property bool backOnline: false
    property string trouble: ""   // shown for a while, so it doesn't hide the lines below for good
    readonly property string message:
        trouble.length > 0 ? trouble
        : offline ? (compact ? qsTr("Offline") : qsTr("Offline · showing downloads. Progress syncs later."))
        : Sync.pendingCount > 0 ? (compact ? qsTr("Syncing %1").arg(Sync.pendingCount) : qsTr("Syncing %n change(s)", "", Sync.pendingCount))
        : backOnline ? qsTr("Back online")
        : ""
    Connections {
        target: Abs
        function onOnlineChanged() { banner.backOnline = Abs.online; if (Abs.online) backTimer.restart() }
    }
    function tell(text) { trouble = text; if (text.length > 0) troubleTimer.restart() }
    Connections { target: Downloads; function onErrorChanged() { banner.tell(Downloads.error) } }
    Connections {
        target: App
        function onLoginsWontLastChanged() {
            if (App.loginsWontLast)
                banner.tell(qsTr("No keyring is running on this computer, so this login is gone after a restart. Start GNOME Keyring or KWallet to keep it."))
        }
    }
    Timer { id: troubleTimer; interval: 12000; onTriggered: banner.trouble = "" }
    Timer { id: backTimer; interval: 4000; onTriggered: banner.backOnline = false }

    x: compact ? parent.width - width - Ui.margin : (parent.width - width) / 2
    y: message.length > 0 ? Theme.spacing : -height - Theme.spacing
    Behavior on y { enabled: !Motion.reduce; NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }
    z: 90
    width: Math.min(parent.width - Ui.margin * 2, row.implicitWidth + Theme.spacing * 3)
    height: label.implicitHeight + Theme.spacing * 1.4
    radius: Ui.pill(height)
    color: Theme.background   // opaque, so page text never shows through
    border.color: Theme.border
    Rectangle { anchors.fill: parent; radius: parent.radius; color: Theme.surfaceAlt }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: Theme.spacing * 0.6
        Icon { anchors.verticalCenter: parent.verticalCenter; size: 15; color: Theme.textMuted
               name: banner.trouble.length > 0 ? "circle-alert" : banner.offline ? "cloud-off" : "refresh-cw" }
        Text { id: label; anchors.verticalCenter: parent.verticalCenter; text: banner.message; color: Theme.text
               width: Math.min(implicitWidth, banner.parent.width - Ui.margin * 2 - Theme.spacing * 5); elide: Text.ElideRight }
    }
    Accessible.role: Accessible.AlertMessage
    Accessible.name: message
}
