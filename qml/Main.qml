// Main window: themed backdrop (color or blurred image, translucent), then the first-run setup,
// the login page or the app shell (phone/tablet or desktop, by Ui.windowClass). Also hosts what
// both shells share: the Mixer sheet, dropping files on the window, the toast line and the two-channel notices, and the keys.
// "--ui-test" shows the shell without a server, "--setup-test" the setup page (CI catches QML errors),
// "--ui-walk" also walks the flows (UiWalk.qml) and quits.
import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import Tympanicz

ApplicationWindow {
    id: root
    width: 1200
    height: 780
    minimumWidth: Ui.phone ? 0 : 340
    minimumHeight: Ui.phone ? 0 : 520
    visible: true
    title: Player.loaded ? Player.title + " – Tympanicz" : "Tympanicz"
    color: "transparent"
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSize

    readonly property bool uiTest: Qt.application.arguments.indexOf("--ui-test") >= 0 || uiWalk
    readonly property bool uiWalk: Qt.application.arguments.indexOf("--ui-walk") >= 0
    readonly property bool setupTest: Qt.application.arguments.indexOf("--setup-test") >= 0   // CI: load the setup page

    // Backdrop: solid color or background image (blurred + dimmed). Kept separate from the
    // content so windowOpacity makes only the backdrop see-through.
    Item {
        anchors.fill: parent
        opacity: Ui.phone ? 1 : Theme.windowOpacity   // phones have no desktop behind the window
        Rectangle { anchors.fill: parent; color: Theme.background }
        GridBackdrop { anchors.fill: parent; visible: Theme.grid }
        Image {
            id: bgImage
            anchors.fill: parent
            source: Theme.backgroundImage
            cache: false   // a theme update can replace the image behind the same file name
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

    // Android closes the app on a Back that nobody took, and a sheet only takes it while something in it has the
    // focus. So every Back that is left over ends up here.
    onClosing: (close) => { if (Qt.platform.os === "android") { close.accepted = false; goBack() } }
    Shortcut { sequence: "Back"; onActivated: root.goBack() }
    function goBack() {
        if (view.sourceComponent === shell) Nav.back()
        else if (App.addingAccount) App.addingAccount = false
        else if (view.sourceComponent === setup && view.item.step > 0) view.item.step--
        else App.moveTaskToBack()
    }

    Loader {
        id: view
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
    Binding { target: Ui; property: "safe"; value: root.SafeArea?.margins ?? ({ left: 0, top: 0, right: 0, bottom: 0 }) }   // not in Qt 6.8 (Debian 13)
    Binding {
        target: Ui; property: "phone"
        value: Qt.platform.os === "android" || Qt.platform.os === "ios" || Qt.application.arguments.indexOf("--mobile") >= 0
    }

    // Shared by both shells: the Mixer (Nav.openMixer) and the toast line (Nav.toast).
    TaskSheet {
        id: mixerSheet
        objectName: "mixerSheet"
        title: qsTr("Mixer")
        MixerPanel { width: parent.width; onSwapped: mixerSheet.close() }
    }
    Connections {
        target: Nav
        function onMixerRequested() { mixerSheet.open() }
        function onMenuRequested(item) { itemMenu.show(item) }
        function onSetupRequested() { setupSheet.open() }
        function onWrappedRequested(year) { Wrapped.open(year); wrapped.open() }
    }
    FileDrop {
        anchors.fill: parent
        z: 10   // over the shell: the whole window takes files
        enabled: root.uiTest || (App.setupDone && !App.addingAccount)
    }
    Toast { parent: Overlay.overlay }
    Banner { parent: Overlay.overlay }
    ContextMenu { id: itemMenu; objectName: "itemMenu" }
    Loader { active: root.uiWalk; sourceComponent: UiWalk { mixer: mixerSheet; menu: itemMenu; warning: makeWarning } }

    // First time the other channel starts this session: say what happened, offer the other mode.
    Connections {
        target: Mixer
        function onCrossStart(started, other, otherPaused, otherPosition) {
            const otherName = other === "music" ? qsTr("Music") : Mixer.speech.title
            const startedName = started === "music" ? qsTr("Music") : qsTr("Your book")
            if (otherPaused)
                Nav.toast(qsTr("%1 started. %2 is paused at %3.").arg(startedName).arg(otherName).arg(App.formatTime(otherPosition)),
                          qsTr("Play both"), () => Mixer.playAll())
            else
                Nav.toast(qsTr("Playing together with %1.").arg(otherName),
                          other === "music" ? qsTr("Pause the music") : qsTr("Pause the book"),
                          () => (other === "music" ? Mixer.music : Mixer.speech).pause())
        }
    }
    Connections {
        target: Mixes
        function onSaveFailed(name) { Nav.toast(qsTr("Could not save %1. Is the disk full?").arg(name)) }
    }
    Connections {
        target: App
        function onPlayFailed(title, skipped) {
            const what = title.length ? qsTr("Can't play %1.").arg(title) : qsTr("Can't play this song.")
            Nav.toast(skipped ? what + " " + qsTr("Skipping to the next one.") : what)
        }
    }
    Connections {
        target: AudiobookMaker
        function onSaid(text) { Nav.toast(text) }
        function onChaptersReady(itemId) { chaptersSheet.show(itemId) }
    }
    WrappedView { id: wrapped }
    SetupSheet { id: setupSheet }
    MadeChaptersSheet { id: chaptersSheet }
    Connections {
        target: OtherDevices
        function onSaid(text) { Nav.toast(text) }
    }
    Connections {
        target: Reader
        function onErrorChanged() { if (Reader.error) Nav.toast(Reader.error) }
    }
    Connections {
        target: Podcasts
        function onSaid(text) { Nav.toast(text) }
    }
    MakeWarning { id: makeWarning }
    Connections {
        target: MakeElsewhere
        function onSaid(text) { Nav.toast(text) }
        function onWarned(job, text) { makeWarning.show(job, text) }
    }
    Connections {
        target: SharedBooks
        function onSaid(text) { Nav.toast(text) }
    }
    // One book at a time: a new one replaces the loaded one, with Undo (its place is saved).
    Connections {
        target: App
        function onItemReplaced(previous) {
            Nav.toast(qsTr("Replaced %1 (saved at %2).").arg(previous.title).arg(App.formatTime(previous.position)),
                      qsTr("Undo"), () => App.playItem(previous.itemId, previous.episodeId))
        }
    }

    Shortcut { sequence: "Space"; onActivated: Player.toggle() }
    Shortcut { sequence: "Shift+Space"; onActivated: Mixer.toggleAll() }
    Shortcut { sequence: "C"; onActivated: Mixer.swapFocus() }
    Shortcut { sequence: "Shift+M"; onActivated: Nav.openMixer() }
    Shortcut { sequence: "Left"; onActivated: Player.skipBack() }
    Shortcut { sequence: "Right"; onActivated: Player.skipForward() }
    Shortcut { sequences: [StandardKey.Find]; onActivated: Nav.search() }
}
