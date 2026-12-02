// Main window: themed backdrop (color or blurred image, translucent), then the login page or the app shell.
// "--ui-test" shows the shell without a server (used by CI to catch QML errors).
import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import Tympanicz

ApplicationWindow {
    id: root
    width: 1200
    height: 780
    minimumWidth: 340
    minimumHeight: 520
    visible: true
    title: Player.loaded ? Player.title + " – Tympanicz" : "Tympanicz"
    color: "transparent"
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSize

    readonly property bool uiTest: Qt.application.arguments.indexOf("--ui-test") >= 0

    // Backdrop: solid color or background image (blurred + dimmed). Kept separate from the
    // content so windowOpacity makes only the backdrop see-through.
    Item {
        anchors.fill: parent
        opacity: Theme.windowOpacity
        Rectangle { anchors.fill: parent; color: Theme.background }
        WaveBackdrop { anchors.fill: parent; visible: Theme.waves && Theme.backgroundImage.length === 0 }
        Image {
            id: bgImage
            anchors.fill: parent
            source: Theme.backgroundImage
            visible: false
            asynchronous: true
            fillMode: ({ cover: Image.PreserveAspectCrop, tile: Image.Tile, center: Image.Pad,
                         stretch: Image.Stretch })[Theme.backgroundFit] ?? Image.PreserveAspectCrop
        }
        MultiEffect {
            anchors.fill: parent
            source: bgImage
            visible: Theme.backgroundImage.length > 0
            blurEnabled: Theme.blurRadius > 0
            blurMax: 64
            blur: Math.min(1, Theme.blurRadius / 64)
        }
        Rectangle {
            anchors.fill: parent
            visible: Theme.backgroundImage.length > 0
            color: Theme.background
            opacity: Theme.backgroundDim
        }
    }

    Loader {
        anchors.fill: parent
        sourceComponent: (Abs.loggedIn && !App.addingAccount) || root.uiTest ? shell : login
    }
    Component { id: login; LoginPage {} }
    Component { id: shell; Loader { sourceComponent: root.mobile ? mobileShell : desktopShell } }
    Component { id: desktopShell; DesktopShell {} }
    Component { id: mobileShell; MobileShell {} }
    readonly property bool mobile: Qt.platform.os === "android" || Qt.platform.os === "ios" || width < 760
                                   || Qt.application.arguments.indexOf("--mobile") >= 0

    Shortcut { sequence: "Space"; onActivated: Player.toggle() }
    Shortcut { sequence: "Left"; onActivated: Player.skipBack() }
    Shortcut { sequence: "Right"; onActivated: Player.skipForward() }
    Shortcut { sequences: [StandardKey.Find]; onActivated: root.searchRequested() }
    signal searchRequested()
}
