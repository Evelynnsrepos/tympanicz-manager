// TaskSheet: the L3 task frame (MAP.md §1): a centred dialog on desktop, a bottom sheet on phones
// that rises from the bottom (M2) and closes on swipe down, Back/Esc or a tap outside. A task
// inside a task swaps this sheet's content; it never opens a second sheet (law S2).
import QtQuick
import QtQuick.Controls
import Tympanicz

Popup {
    id: sheet
    property string title: ""
    default property alias content: body.data
    readonly property bool bottom: Ui.mobileShell
    parent: Overlay.overlay
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    width: bottom ? parent.width : Math.min(parent.width - Theme.spacing * 4, 560)
    height: Math.min(parent.height * (bottom ? 0.9 : 0.85), implicitHeight)
    x: (parent.width - width) / 2
    // The phone sheet rises by animating `rise` (0..1) rather than y, so y keeps following the
    // height: content is laid out only once the sheet shows, after the transition has started.
    property real rise: 1
    y: bottom ? parent.height - height * (Motion.reduce ? 1 : rise) : (parent.height - height) / 2
    padding: Theme.spacing * 2
    topPadding: bottom ? Theme.spacing * 1.2 : Theme.spacing * 2

    Overlay.modal: Rectangle { color: Theme.background; opacity: 0.6 }

    enter: Transition {
        NumberAnimation {
            property: sheet.bottom && !Motion.reduce ? "rise" : "opacity"
            from: 0; to: 1
            duration: Motion.durMedium; easing.type: Motion.ease
        }
    }
    exit: Transition {
        NumberAnimation {
            property: sheet.bottom && !Motion.reduce ? "rise" : "opacity"
            to: 0
            duration: Motion.durMedium; easing.type: Motion.easeIn
        }
    }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.background
        border.color: Theme.border
        Rectangle {   // square bottom corners on the phone sheet: it sits on the screen edge
            visible: sheet.bottom
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 1 }
            height: parent.radius
            color: parent.color
        }
    }

    contentItem: Column {
        spacing: Theme.spacing
        // Grab handle: drag it down to close (phone). The ✕ / Back do the same (law N6).
        Item {
            visible: sheet.bottom
            width: parent.width
            height: Theme.spacing * 2.4
            Rectangle {
                anchors.centerIn: parent
                width: 40; height: 4; radius: 2
                color: Theme.border
            }
            DragHandler {
                target: null
                xAxis.enabled: false
                onActiveChanged: if (!active && translation.y > 60) sheet.close()
            }
        }
        Item {
            visible: sheet.title.length > 0
            width: parent.width
            height: titleText.implicitHeight
            Heading { id: titleText; width: parent.width - closeBtn.width; level: 2; text: sheet.title }
            IconButton {
                id: closeBtn
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                iconName: "x"
                tip: qsTr("Close")
                Accessible.name: qsTr("Close")
                onClicked: sheet.close()
            }
        }
        Item {
            id: body
            width: parent.width
            height: childrenRect.height
        }
    }
}
