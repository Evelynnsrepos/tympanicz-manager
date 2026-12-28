// MakeTarget: where an audiobook is made: on this device, on another computer of the user, or on the server
// (MakeElsewhere). Says beforehand what happens when that computer is off.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: root
    readonly property var options: [{ id: "here", name: Ui.phone ? qsTr("This device") : qsTr("This computer") }]
        .concat(MakeElsewhere.makers.map(m => ({ id: m.id, name: m.online ? qsTr("%1 (on)").arg(m.name) : qsTr("%1 (off right now)").arg(m.name) })))
        .concat([{ id: "server", name: qsTr("My server") }])
    readonly property var maker: MakeElsewhere.makers.find(m => m.id === MakeElsewhere.target) || null
    readonly property bool elsewhere: MakeElsewhere.available && MakeElsewhere.target !== "here"
    spacing: Theme.spacing
    visible: MakeElsewhere.available

    SettingRow {
        label: qsTr("Make it on")
        TComboBox {
            width: parent.width
            model: root.options.map(o => o.name)
            currentIndex: root.options.findIndex(o => o.id === MakeElsewhere.target)
            onModelChanged: currentIndex = Qt.binding(() => root.options.findIndex(o => o.id === MakeElsewhere.target))
            onActivated: MakeElsewhere.target = root.options[currentIndex].id
            Accessible.name: qsTr("Make it on")
        }
    }
    VoicePicker {
        visible: root.elsewhere && MakeElsewhere.voices.length > 0
        voices: MakeElsewhere.voices
        voice: MakeElsewhere.voice
        onPicked: voice => MakeElsewhere.voice = voice
    }
    PresetEditor {
        Layout.fillWidth: true
        visible: root.maker !== null && about.presets !== undefined
        about: MakeElsewhere.bookVoices
        onSaved: preset => MakeElsewhere.changePreset(preset)
        onRemoved: name => MakeElsewhere.changePreset({ name: name, remove: true })
    }
    TCheckBox {
        visible: root.maker !== null
        text: qsTr("Use my server when it is off")
        checked: MakeElsewhere.serverStepsIn
        onToggled: MakeElsewhere.serverStepsIn = checked
    }
    Text {
        Layout.fillWidth: true
        visible: root.elsewhere
        wrapMode: Text.Wrap
        color: root.maker && !root.maker.online ? Theme.text : Theme.textMuted
        text: !root.maker ? qsTr("Read4U on your server makes it and puts it on Audiobookshelf. That can take long without a graphics card.")
            : root.maker.online ? qsTr("%1 makes it with its Read4U and graphics card and puts it on Audiobookshelf.").arg(root.maker.name)
            : MakeElsewhere.serverStepsIn ? qsTr("%1 is off right now, so your server would make it. You can stop that at any time under Create.").arg(root.maker.name)
            : qsTr("%1 is off right now. The audiobook waits until it is on again.").arg(root.maker.name)
    }
}
