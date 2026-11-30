// Cover: rounded cover art with a placeholder initial while loading or when missing.
import QtQuick

Rectangle {
    id: root
    property string source: ""
    property string fallbackText: ""
    radius: Theme.radiusSmall
    color: Theme.surfaceAlt
    clip: true

    Text {
        anchors.centerIn: parent
        visible: img.status !== Image.Ready
        text: root.fallbackText.length ? root.fallbackText.charAt(0).toUpperCase() : "♪"
        color: Theme.textMuted
        font.pixelSize: Math.max(12, root.height / 3)
    }
    Image {
        id: img
        anchors.fill: parent
        source: root.source
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        sourceSize.width: 400
    }
}
