// Toast: one line of feedback at the bottom of the window with an optional action (Undo, Play
// both, ...). Shows what Nav.toast sends; a newer toast replaces the one on screen. Hides after
// six seconds, or at once when its action is pressed.
import QtQuick
import Tympanicz

Rectangle {
    id: toast
    property string text: ""
    property string actionText: ""
    property var action: null
    property bool shown: false

    anchors.horizontalCenter: parent.horizontalCenter
    y: parent.height - (shown ? height + bottomGap : 0)
    property real bottomGap: Ui.mobileShell ? 180 : 130   // clear of the mini player / player bar
    width: Math.min(parent.width - Ui.margin * 2, row.implicitWidth + Theme.spacing * 3)
    height: Math.max(Ui.touchMin, label.implicitHeight + Theme.spacing * 1.4)
    radius: Theme.radiusSmall
    color: Theme.background   // opaque, so page text never shows through
    border.color: Theme.border
    Rectangle { anchors.fill: parent; radius: parent.radius; color: Theme.surfaceAlt }
    opacity: shown ? 1 : 0
    visible: opacity > 0
    z: 100
    Behavior on y { enabled: !Motion.reduce; NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }
    Behavior on opacity { NumberAnimation { duration: Motion.durShort } }
    Accessible.role: Accessible.AlertMessage
    Accessible.name: text

    Connections {
        target: Nav
        function onToastRequested(text, actionText, action) {
            toast.text = text
            toast.actionText = actionText
            toast.action = action
            toast.shown = true
            hide.restart()
        }
    }
    Timer { id: hide; interval: 6000; onTriggered: toast.shown = false }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: Theme.spacing * 1.5
        Text {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, toast.parent.width - Ui.margin * 2 - Theme.spacing * 3 - (act.visible ? act.width + row.spacing : 0))
            text: toast.text
            color: Theme.text
            wrapMode: Text.Wrap
        }
        Text {
            id: act
            anchors.verticalCenter: parent.verticalCenter
            visible: toast.actionText.length > 0
            text: toast.actionText
            color: Theme.accent
            font.bold: true
            TapHandler {
                onTapped: { const a = toast.action; toast.shown = false; if (a) a() }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
    }
}
