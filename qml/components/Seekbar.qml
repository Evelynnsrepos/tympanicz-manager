// Seekbar: themed slider used for playback position, speed and volume.
import QtQuick
import QtQuick.Controls

Slider {
    id: control
    implicitHeight: 24
    background: Rectangle {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth
        height: 4
        radius: 2
        color: Theme.border
        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: 2
            color: Theme.accent
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.pressed || control.hovered ? 14 : 10
        height: width
        radius: width / 2
        color: Theme.accent
    }
}
