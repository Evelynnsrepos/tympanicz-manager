// Main window: themed backdrop (color or blurred image, translucent), then the first-run setup,
// the login page or the app shell (phone/tablet or desktop, by Ui.windowClass).
// "--ui-test" shows the shell without a server, "--setup-test" the setup page (CI catches QML errors).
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
    readonly property bool setupTest: Qt.application.arguments.indexOf("--setup-test") >= 0   // CI: load the setup page

    // Backdrop: solid color or background image (blurred + dimmed). Kept separate from the
    // content so windowOpacity makes only the backdrop see-through.
    Item {
        anchors.fill: parent
        opacity: Theme.windowOpacity
        Rectangle { anchors.fill: parent; color: Theme.background }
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
        // Shell also without Audiobookshelf when it was skipped in setup (no server saved yet).
        sourceComponent: root.setupTest ? setup : root.uiTest ? shell : !App.setupDone ? setup
                         : (Abs.loggedIn || Abs.serverUrl.length === 0) && !App.addingAccount ? shell : login
    }
    Component { id: setup; SetupPage {} }
    Component { id: login; LoginPage {} }
    Component { id: shell; Loader { sourceComponent: Ui.mobileShell ? mobileShell : desktopShell } }
    Component { id: desktopShell; DesktopShell {} }
    Component { id: mobileShell; MobileShell {} }
    // Window class (UI-PLAN §3): pages read Ui.windowClass instead of measuring widths themselves.
    Binding { target: Ui; property: "windowWidth"; value: root.width }
    Binding { target: Ui; property: "windowHeight"; value: root.height }
    Binding {
        target: Ui; property: "phone"
        value: Qt.platform.os === "android" || Qt.platform.os === "ios" || Qt.application.arguments.indexOf("--mobile") >= 0
    }

    Shortcut { sequence: "Space"; onActivated: Player.toggle() }
    Shortcut { sequence: "Left"; onActivated: Player.skipBack() }
    Shortcut { sequence: "Right"; onActivated: Player.skipForward() }
    Shortcut { sequences: [StandardKey.Find]; onActivated: root.searchRequested() }
    signal searchRequested()
}
