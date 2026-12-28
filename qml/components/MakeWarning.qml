// MakeWarning: comes up when the user's server takes over an audiobook because their computer is off
// (MakeElsewhere.warned). It stays until it is answered, so nobody misses it, and it can stop the server at once.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Popup {
    id: root
    property string job
    property string text
    readonly property var current: MakeElsewhere.jobs.find(j => j.id === root.job) || null
    function show(id, message) { job = id; text = message; open() }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent.width - 32, 460)
    modal: true
    closePolicy: Popup.CloseOnEscape
    padding: Theme.spacing * 2
    background: Rectangle { radius: Theme.radius; color: Theme.background; border.color: Theme.alert; border.width: 2
        Rectangle { anchors { fill: parent; margins: 2 } radius: parent.radius; color: Theme.surface } }

    ColumnLayout {
        width: parent.width
        spacing: Theme.spacing * 1.5
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            Icon { name: "circle-alert"; color: Theme.alert }
            Text { Layout.fillWidth: true; wrapMode: Text.Wrap; font.bold: true; font.pixelSize: Theme.fontSize * 1.2; color: Theme.text; text: qsTr("Your server is making the audiobook") }
        }
        Text { Layout.fillWidth: true; visible: text.length > 0; text: root.current ? root.current.title : ""; color: Theme.textMuted; elide: Text.ElideRight }
        Text { Layout.fillWidth: true; wrapMode: Text.Wrap; color: Theme.text; text: root.text }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton { text: qsTr("Stop the server"); primary: true; onClicked: { MakeElsewhere.stop(root.job); root.close() } }
            TButton { visible: root.current !== null && root.current.canWait; text: qsTr("Wait for my computer"); onClicked: { MakeElsewhere.waitForComputer(root.job); root.close() } }
            TButton { text: qsTr("Let it go on"); onClicked: root.close() }
        }
    }
}
