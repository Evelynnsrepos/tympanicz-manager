// Swap: text that changes with a short rise: the old line rises out while the new one rises in
// (track and chapter titles, lyric lines, the desk line). Reduced motion: a cross-fade.
// Signal motion: the new text decodes in place instead (Decode).
import QtQuick
import Tympanicz

Item {
    id: swap
    property string text: ""
    property color color: Theme.text
    property font font: Qt.font({ family: Theme.fontFamily, pixelSize: Theme.fontSize })
    property int elide: Text.ElideRight
    property int horizontalAlignment: Text.AlignLeft
    property string _old: ""
    property string _last: ""
    property real phase: 1
    implicitWidth: now.implicitWidth
    implicitHeight: now.implicitHeight
    clip: true

    onTextChanged: {
        _old = _last
        _last = text
        if (!Motion.signal)
            rise.restart()
    }
    Component.onCompleted: _last = text
    NumberAnimation {
        id: rise
        target: swap; property: "phase"; from: 0; to: 1
        duration: Motion.durMedium; easing.type: Motion.ease
    }
    readonly property real travel: Motion.reduce ? 0 : height * 0.6

    Decode {
        visible: Motion.signal
        width: swap.width
        target: swap.text
        color: swap.color; font: swap.font; elide: swap.elide; horizontalAlignment: swap.horizontalAlignment
    }
    Text {
        visible: !Motion.signal && opacity > 0
        width: swap.width
        y: -swap.phase * swap.travel
        opacity: 1 - swap.phase
        text: swap._old
        color: swap.color; font: swap.font; elide: swap.elide; horizontalAlignment: swap.horizontalAlignment
    }
    Text {
        id: now
        visible: !Motion.signal
        width: swap.width
        y: (1 - swap.phase) * swap.travel
        opacity: swap.phase
        text: swap.text
        color: swap.color; font: swap.font; elide: swap.elide; horizontalAlignment: swap.horizontalAlignment
    }
}
