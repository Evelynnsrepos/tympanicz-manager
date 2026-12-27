// IconButton: round, flat button showing a Lucide icon (Icon.qml). "big" makes the accent play
// button; "active" lights a toggle (shuffle, repeat) in the accent with a small dot under it.
import QtQuick
import QtQuick.Controls
import Tympanicz

AbstractButton {
    id: control
    property string iconName: ""
    property bool big: false
    property bool active: true    // toggles: false draws the icon muted
    property bool toggle: false   // shows the active dot
    property bool filled: big     // solid glyph
    property real iconSize: big ? 22 : 18
    property alias tip: tipText.text
    implicitWidth: big ? 52 : 38
    implicitHeight: implicitWidth
    hoverEnabled: true
    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: control.iconName
            size: control.iconSize
            filled: control.filled
            color: control.big ? Theme.accentText
                 : !control.active ? Theme.textMuted
                 : control.toggle || control.hovered ? Theme.accent : Theme.text
        }
        Rectangle {
            visible: control.toggle && control.active
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 2 }
            width: 4; height: 4; radius: 2
            color: Theme.accent
        }
    }
    background: Rectangle {
        radius: Ui.pill(width)
        color: control.big ? Theme.accent : Theme.surfaceAlt
        opacity: control.big ? (control.down ? 0.8 : 1) : (control.hovered ? 0.9 : 0)
        scale: control.big && control.hovered ? 1.06 : 1
        Behavior on scale { NumberAnimation { duration: Motion.durShort; easing.type: Motion.ease } }
        Behavior on opacity { NumberAnimation { duration: Motion.durShort } }
        layer.enabled: control.big && Theme.glow > 0
        layer.effect: GlowEffect {}
    }
    ToolTip { id: tipText; visible: control.hovered && text.length > 0; delay: 600 }
}
