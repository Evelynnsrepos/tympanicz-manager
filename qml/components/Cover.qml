// Cover: cover art clipped to the rounded shape (radius; a circle when radius = width / 2),
// with a placeholder initial while loading or when missing (or a PixelCover with effects.pixelCovers).
import QtQuick
import QtQuick.Effects

Rectangle {
    id: root
    property string source: ""
    property string fallbackText: ""
    radius: Theme.radiusSmall
    color: Theme.surfaceAlt

    PixelCover {
        anchors.fill: parent
        visible: Theme.pixelCovers && img.status !== Image.Ready && root.fallbackText.length > 0
        title: root.fallbackText
    }
    Text {
        anchors.centerIn: parent
        visible: img.status !== Image.Ready && !(Theme.pixelCovers && root.fallbackText.length > 0)
        text: root.fallbackText.length ? root.fallbackText.charAt(0).toUpperCase() : "♪"
        color: Theme.textMuted
        font.pixelSize: Math.max(12, root.height / 3)
    }
    Image {
        id: img
        anchors.fill: parent
        source: root.source
        visible: false
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        sourceSize.width: 400
    }
    // clip only cuts rectangles, so the rounded corners come from a mask.
    Item {
        id: mask
        anchors.fill: parent
        visible: false
        layer.enabled: true
        Rectangle { anchors.fill: parent; radius: root.radius; color: "black" }
    }
    MultiEffect {
        anchors.fill: parent
        source: img
        visible: img.status === Image.Ready
        maskEnabled: true
        maskSource: mask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
    }
}
