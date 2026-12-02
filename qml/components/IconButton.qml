// IconButton: round, flat button showing a text glyph (▶, ⏸, ⏪ ...). "big" makes the accent play button.
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: control
    property string glyph: ""
    property bool big: false
    property alias tip: tipText.text
    implicitWidth: big ? 56 : 40
    implicitHeight: implicitWidth
    contentItem: Text {
        text: control.glyph + "\uFE0E"   // text presentation: no color emoji for ⏸ ⏮ 🔁
        color: control.big ? Theme.accentText : Theme.text
        font.pixelSize: control.big ? 22 : 17
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        radius: width / 2
        color: control.big ? Theme.accent : (control.hovered ? Theme.surfaceAlt : "transparent")
        opacity: control.down ? 0.75 : 1
    }
    ToolTip { id: tipText; visible: control.hovered && text.length > 0; delay: 600 }
}
