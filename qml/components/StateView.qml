// StateView: the non-content states every list draws (law FB1, docs/ui/INPUT.md §6). Lay it over
// the list and set `mode`: "loading" shows skeleton tiles (or rows) that breathe, "empty",
// "offline" and "error" show an icon, one line and an optional button; "" hides it.
import QtQuick
import Tympanicz

Item {
    id: view
    property string mode: ""            // loading | empty | offline | error | ""
    property string text: ""
    property string actionText: ""
    property bool rows: false           // skeleton rows instead of tiles
    signal acted()
    visible: mode.length > 0

    // Loading: grey shapes where content will be. They breathe unless motion is reduced.
    Flow {
        visible: view.mode === "loading"
        anchors.fill: parent
        spacing: Theme.spacing
        clip: true
        readonly property real cell: view.rows ? parent.width : Ui.cellWidth(parent.width) - Theme.spacing
        Repeater {
            model: view.rows ? 8 : 12
            Rectangle {
                width: parent.cell
                height: view.rows ? Ui.touchMin : parent.cell
                radius: view.rows ? Theme.radiusSmall : Theme.radiusLarge
                color: Theme.tile
                SequentialAnimation on opacity {
                    running: view.mode === "loading" && !Motion.reduce && view.visible
                    loops: Animation.Infinite
                    NumberAnimation { from: 1; to: 0.45; duration: Motion.durLong * 2; easing.type: Motion.sweep }
                    NumberAnimation { from: 0.45; to: 1; duration: Motion.durLong * 2; easing.type: Motion.sweep }
                }
            }
        }
    }

    Column {
        visible: view.mode !== "loading"
        anchors.centerIn: parent
        width: Math.min(parent.width - Ui.margin * 2, 420)
        spacing: Theme.spacing
        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: view.mode === "offline" ? "cloud-off" : view.mode === "error" ? "circle-alert" : "library-big"
            size: 32
            color: Theme.textMuted
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: view.text
            color: Theme.textMuted
            font.pixelSize: Theme.fontSize * 1.1
        }
        TButton {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: view.actionText.length > 0
            text: view.actionText
            onClicked: view.acted()
        }
    }
    Accessible.role: Accessible.StaticText
    Accessible.name: view.mode === "loading" ? qsTr("Loading") : view.text
}
