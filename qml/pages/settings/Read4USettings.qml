// Read4USettings: Settings › Read4U, also shown in the audiobook dialog when Read4U is the voice: use the
// usual Read4U setup or one just for Tympanicz, where the r4u program is, the audiobook voices, what it runs
// on and how busy it keeps the graphics card, presets, and the way to Read4U's own window for cloning.
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: pane
    readonly property var devices: ["auto", "gpu", "cpu"]
    spacing: Theme.spacing
    readonly property bool idle: !AudiobookMaker.busy   // one book, one voice; only the graphics card limit counts at once
    onVisibleChanged: if (visible) Read4U.refresh()
    Component.onCompleted: if (visible) Read4U.refresh()

    SettingRow {
        enabled: pane.idle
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
        enabled: pane.idle
        label: qsTr("Read4U program")
        TField { width: parent.width; text: Read4U.path; onEditingFinished: { Read4U.path = text; text = Qt.binding(() => Read4U.path) } }
        TButton { text: qsTr("Browse…"); onClicked: programDialog.open() }
        TButton { text: qsTr("Check again"); enabled: !Read4U.busy; onClicked: Read4U.refresh() }
    }
    VoiceStatus { Layout.fillWidth: true; text: Read4U.status }
    component BookVoice: SettingRow {
        id: bookVoice
        property var voices: []
        property string voice
        signal picked(string voice)
        visible: Read4U.ready && voices.length > 0
        enabled: pane.idle
        TComboBox {
            width: parent.width
            enabled: !Read4U.busy
            model: bookVoice.voices.map(v => Read4U.describe(v))
            currentIndex: bookVoice.voices.indexOf(bookVoice.voice)
            onModelChanged: currentIndex = Qt.binding(() => bookVoice.voices.indexOf(bookVoice.voice))   // a new list starts at 0
            onActivated: bookVoice.picked(bookVoice.voices[currentIndex])
            Accessible.name: bookVoice.label
        }
    }
    BookVoice { label: Read4U.germanVoices.length > 0 ? qsTr("Voice for English books") : qsTr("Audiobook voice"); voices: Read4U.voices; voice: Read4U.voice; onPicked: voice => Read4U.setVoice(voice) }
    BookVoice { label: qsTr("Voice for German books"); voices: Read4U.germanVoices; voice: Read4U.germanVoice; onPicked: voice => Read4U.setVoice(voice, "de") }
    SettingRow {
        visible: Read4U.ready
        enabled: pane.idle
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
        visible: Read4U.ready && Read4U.gpuLimit > 0 && Read4U.device !== "cpu"
        label: qsTr("Graphics card for books")
        TComboBox {
            readonly property var limits: [100, 50, 25].concat([100, 50, 25].indexOf(Read4U.gpuLimit) < 0 ? [Read4U.gpuLimit] : [])
            width: parent.width
            enabled: !Read4U.busy
            model: limits.map(n => n === 100 ? qsTr("All of it, fastest") : n === 50 ? qsTr("Half, so you can use the computer") : n === 25 ? qsTr("A quarter, slowest") : qsTr("%1 percent").arg(n))
            currentIndex: limits.indexOf(Read4U.gpuLimit)
            onModelChanged: currentIndex = Qt.binding(() => limits.indexOf(Read4U.gpuLimit))
            onActivated: Read4U.setGpuLimit(limits[currentIndex])
            Accessible.name: qsTr("Graphics card for books")
        }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("With half of it a book takes about twice as long. You can change this while a book is being made.")
        }
    }
    PresetEditor {
        Layout.fillWidth: true
        visible: Read4U.ready && about.presets !== undefined
        about: Read4U.bookVoices
        onSaved: preset => { if (!Read4U.savePreset(preset)) Nav.toast(qsTr("Read4U can't make this preset. Give it a short name of letters and numbers.")) }
        onRemoved: name => Read4U.removePreset(name)
    }
    SettingRow {
        visible: Read4U.ready
        enabled: pane.idle
        TButton { text: qsTr("Voices and cloning…"); onClicked: Read4U.openSetup() }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("Opens Read4U's own window: hear every voice, clone one, and choose the voices for books.")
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
