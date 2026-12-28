// MakeJobRow: one audiobook that another device makes, for MakePage: how far it is, a warning for as long as the
// server makes it because the computer is off, and the buttons to pause
// or stop it, choose another voice, or have it made somewhere else.
import QtQuick
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: row
    required property var modelData
    readonly property bool warns: modelData.warning.length > 0
    implicitHeight: content.implicitHeight + Theme.spacing * 2
    radius: Theme.radiusSmall
    color: Theme.surface
    border.color: warns ? Theme.alert : Theme.border
    border.width: warns ? 2 : 1

    ColumnLayout {
        id: content
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.spacing }
        spacing: Theme.spacing
        Text { Layout.fillWidth: true; text: row.modelData.title; color: Theme.text; font.bold: true; elide: Text.ElideRight }
        RowLayout {
            Layout.fillWidth: true
            visible: row.warns
            spacing: Theme.spacing
            Icon { name: "circle-alert"; color: Theme.alert }
            Text { Layout.fillWidth: true; text: row.modelData.warning; color: Theme.text; wrapMode: Text.Wrap }
        }
        Text { Layout.fillWidth: true; text: row.modelData.text; color: Theme.textMuted; wrapMode: Text.Wrap }
        TProgress { Layout.fillWidth: true; visible: row.modelData.canStop; value: row.modelData.progress }
        VoicePicker {
            visible: row.modelData.canStop && row.modelData.voices.length > 0
            voices: row.modelData.voices
            voice: row.modelData.voice
            onPicked: voice => MakeElsewhere.setJobVoice(row.modelData.id, voice)
        }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton { visible: row.modelData.book.length > 0; iconName: "play"; text: qsTr("Play"); onClicked: App.playItem(row.modelData.book, "") }
            TButton {
                visible: row.modelData.canStop
                primary: row.modelData.paused
                iconName: row.modelData.paused ? "play" : "pause"
                text: row.modelData.paused ? qsTr("Resume making it") : qsTr("Pause making it")
                onClicked: row.modelData.paused ? MakeElsewhere.resume(row.modelData.id) : MakeElsewhere.pause(row.modelData.id)
            }
            TButton { visible: row.modelData.canStop; primary: row.warns && !row.modelData.paused; text: row.warns ? qsTr("Stop the server") : qsTr("Stop"); onClicked: MakeElsewhere.stop(row.modelData.id) }
            TButton { visible: row.modelData.canWait; text: qsTr("Wait for my computer"); onClicked: MakeElsewhere.waitForComputer(row.modelData.id) }
            TButton { visible: row.modelData.canUseServer; text: qsTr("Use my server"); onClicked: MakeElsewhere.useServer(row.modelData.id) }
            TButton { visible: row.modelData.canMakeAll; text: qsTr("Make all chapters"); onClicked: MakeElsewhere.makeAll(row.modelData.id) }
            TButton { visible: !row.modelData.canStop; text: qsTr("Remove from list"); onClicked: MakeElsewhere.stop(row.modelData.id) }
        }
    }
}
