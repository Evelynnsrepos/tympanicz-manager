// MoreSheet: the phone dock's fifth slot (docs/ui/MAP.md §2): the account in its header (who you
// are, which server, progress waiting to sync), then Create, Downloads, Stats and Settings.
import QtQuick
import QtQuick.Controls
import Tympanicz

TaskSheet {
    id: more
    property var entries: []          // [[key, label, icon], ...]
    signal activated(var key)

    Column {
        width: parent.width
        spacing: Theme.spacing * 0.4

        Row {   // account
            width: parent.width
            spacing: Theme.spacing
            bottomPadding: Theme.spacing
            Rectangle {
                width: 44; height: 44; radius: 22
                color: "transparent"
                border.color: Theme.accent
                border.width: 1.5
                Text {
                    anchors.centerIn: parent
                    text: Abs.username.length ? Abs.username[0].toUpperCase() : "·"
                    color: Theme.accent
                    font.family: Theme.displayFamily
                    font.pixelSize: Theme.fontSize * 1.5
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - 44 - parent.spacing
                Heading { level: 3; width: parent.width; text: Abs.username.length ? Abs.username : qsTr("Not signed in"); elide: Text.ElideRight }
                Text {
                    width: parent.width
                    text: Abs.serverUrl + (Sync.pendingCount > 0 ? " · " + qsTr("%1 unsynced").arg(Sync.pendingCount) : "")
                    color: Sync.pendingCount > 0 ? Theme.accentAlt : Theme.textMuted
                    elide: Text.ElideMiddle
                    font.pixelSize: Theme.fontSize * 0.85
                }
            }
        }

        Flow {
            width: parent.width
            spacing: parent.spacing
            Repeater {
                model: more.entries
                ItemDelegate {
                    required property var modelData
                    width: Ui.low ? (parent.width - parent.spacing) / 2 : parent.width
                    height: Ui.touchMin + 4
                    onClicked: { more.close(); more.activated(modelData[0]) }
                    contentItem: Row {
                        spacing: Theme.spacing
                        Icon { anchors.verticalCenter: parent.verticalCenter; name: modelData[2]; color: Theme.accent }
                        Heading { anchors.verticalCenter: parent.verticalCenter; level: 3; text: modelData[1] }
                    }
                    background: Rectangle { radius: Theme.radiusSmall; color: parent.down ? Theme.surfaceAlt : "transparent" }
                }
            }
        }
    }
}
