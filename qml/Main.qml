// Main window: themed translucent backdrop, then the login page or the app shell.
// "--ui-test" shows the shell without a server (used by CI to catch QML errors).
import QtQuick
import QtQuick.Controls
import Tympanicz

ApplicationWindow {
    id: root
    width: 1200
    height: 780
    minimumWidth: 720
    minimumHeight: 520
    visible: true
    title: Player.loaded ? Player.title + " – Tympanicz" : "Tympanicz"
    color: "transparent"
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSize

    readonly property bool uiTest: Qt.application.arguments.indexOf("--ui-test") >= 0

    // Separate item so windowOpacity fades only the backdrop, not the content.
    Rectangle {
        anchors.fill: parent
        color: Theme.background
        opacity: Theme.windowOpacity
    }

    Loader {
        anchors.fill: parent
        sourceComponent: Abs.loggedIn || root.uiTest ? shell : login
    }
    Component { id: login; LoginPage {} }
    Component { id: shell; DesktopShell {} }

    Shortcut { sequence: "Space"; onActivated: Player.toggle() }
    Shortcut { sequence: "Left"; onActivated: Player.skipBack() }
    Shortcut { sequence: "Right"; onActivated: Player.skipForward() }
    Shortcut { sequences: [StandardKey.Find]; onActivated: root.searchRequested() }
    signal searchRequested()
}
