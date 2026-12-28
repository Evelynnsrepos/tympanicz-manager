// RemotePill: one line above the phone's mini player while another device of the user plays (OtherDevices): what
// and where, play/pause, and a tap opens the remote (RemoteSheet). Gone while this phone plays something itself.
import QtQuick
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: pill
    signal expand()
    readonly property var there: OtherDevices.current
    // It played while the app was open, so it stays for going on after a pause.
    property bool live: false
    onThereChanged: live = !!there.loaded && (live || !!there.playing)
    visible: live && !Mixer.anyPlaying
    implicitHeight: Ui.touchMin + Theme.spacing * 0.6
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.accent

    TapHandler { onTapped: pill.expand() }
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Control %1").arg(there.name || "")
    Accessible.onPressAction: pill.expand()

    RowLayout {
        anchors { fill: parent; leftMargin: Theme.spacing * 1.2; rightMargin: Theme.spacing * 0.6 }
        spacing: Theme.spacing
        Icon { name: "monitor-speaker"; color: Theme.accent; size: 20 }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { Layout.fillWidth: true; text: pill.there.title || ""; color: Theme.text; elide: Text.ElideRight }
            Text {
                Layout.fillWidth: true
                text: (pill.there.focusedPlaying ? qsTr("Playing on %1") : qsTr("Paused on %1")).arg(pill.there.name || "")
                color: Theme.textMuted
                font.pixelSize: Theme.fontSize * 0.85
                elide: Text.ElideRight
            }
        }
        IconButton {
            implicitWidth: Ui.touchMin
            iconName: pill.there.focusedPlaying ? "pause" : "play"
            tip: pill.there.focusedPlaying ? qsTr("Pause") : qsTr("Play")
            Accessible.name: tip
            onClicked: OtherDevices.send(pill.there.focusedPlaying ? "pause" : "play")
        }
    }
}
