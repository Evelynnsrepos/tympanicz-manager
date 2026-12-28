// Read4USettings: Settings › Read4U, also shown in the audiobook dialog when Read4U is the voice: use the
// usual Read4U setup or one just for Tympanicz, where the r4u program is, the audiobook voice, what it runs
// on, and the way to Read4U's own window for cloning.
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: pane
    readonly property var devices: ["auto", "gpu", "cpu"]
    spacing: Theme.spacing
    enabled: !AudiobookMaker.busy   // one book, one voice
    onVisibleChanged: if (visible) Read4U.refresh()
    Component.onCompleted: if (visible) Read4U.refresh()

    SettingRow {
        label: qsTr("Voices and settings")
        TCheckBox { autoExclusive: true; text: qsTr("My Read4U settings"); checked: !Read4U.own; onClicked: Read4U.own = false }
        TCheckBox { autoExclusive: true; text: qsTr("Just for Tympanicz"); checked: Read4U.own; onClicked: Read4U.own = true }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: Read4U.own ? qsTr("Tympanicz has its own voices and settings. Your usual Read4U setup stays as it is.")
                             : qsTr("What you change here also changes your usual Read4U setup.")
        }
    }
    SettingRow {
        label: qsTr("Read4U program")
        TField { width: parent.width; text: Read4U.path; onEditingFinished: { Read4U.path = text; text = Qt.binding(() => Read4U.path) } }
        TButton { text: qsTr("Browse…"); onClicked: programDialog.open() }
        TButton { text: qsTr("Check again"); enabled: !Read4U.busy; onClicked: Read4U.refresh() }
    }
    VoiceStatus { Layout.fillWidth: true; text: Read4U.status }
    SettingRow {
        visible: Read4U.ready
        label: qsTr("Audiobook voice")
        TComboBox {
            width: parent.width
            enabled: !Read4U.busy
            model: Read4U.voices
            currentIndex: Read4U.voices.indexOf(Read4U.voice)
            onModelChanged: currentIndex = Qt.binding(() => Read4U.voices.indexOf(Read4U.voice))   // a new list starts at 0
            onActivated: Read4U.setVoice(Read4U.voices[currentIndex])
            Accessible.name: qsTr("Audiobook voice")
        }
    }
    SettingRow {
        visible: Read4U.ready
        label: qsTr("Runs on")
        TComboBox {
            width: parent.width
            enabled: !Read4U.busy
            model: [qsTr("Automatic (graphics card if there is one)"), qsTr("Graphics card"), qsTr("Processor (keeps the graphics card free)")]
            currentIndex: pane.devices.indexOf(Read4U.device)
            onActivated: Read4U.setDevice(pane.devices[currentIndex])
            Accessible.name: qsTr("Runs on")
        }
    }
    SettingRow {
        visible: Read4U.ready
        TButton { text: qsTr("Voices and cloning…"); onClicked: Read4U.openSetup() }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("Opens Read4U's own window: clone a voice, and choose the voice for German books.")
        }
    }
    SettingRow {
        visible: Read4U.ready || MakeForOthers.enabled
        label: qsTr("My other devices")
        TCheckBox {
            enabled: AccountSync.linked || checked
            text: qsTr("Make audiobooks here for my other devices")
            checked: MakeForOthers.enabled
            onToggled: MakeForOthers.enabled = checked
        }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: AccountSync.linked ? qsTr("Your phone can then ask this computer for an audiobook, also away from home. Tympanicz has to be running here; its tray icon is enough.")
                                     : qsTr("Your devices find each other through your sync server. Link this computer to it first (Settings > Account).")
        }
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Theme.textMuted
        text: qsTr("Read4U speaks audiobooks with natural voices and finds the chapters of PDFs. Everything runs on your computer.")
    }
    FileDialog { id: programDialog; title: qsTr("Read4U program"); onAccepted: Read4U.path = selectedFile.toString() }
}
