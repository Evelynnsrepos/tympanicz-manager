// PresetEditor: make, change or remove a Read4U preset for books: a name, an English and a German voice, and how
// much time Read4U may take. Folded away behind a button. `about` is Read4USetup.bookVoices, of this computer or,
// on the phone, of the one that makes the books.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: root
    property var about: ({})
    signal saved(var preset)      // {name, quality, en, de}
    signal removed(string name)
    readonly property var presets: about.presets || []
    readonly property var qualities: ["best", "balanced", "fast", "auto"]
    property bool open: false
    property var preset: null     // the one being changed, null = a new one
    property string quality: "balanced"
    property string en
    property string de
    readonly property string name: preset ? preset.name : nameField.text.trim()
    function pick(p) {
        preset = p
        quality = p ? p.quality : "balanced"
        en = p ? p.en : ""
        de = p ? p.de : ""
    }
    visible: about.presets !== undefined
    spacing: Theme.spacing

    component Choice: SettingRow {
        id: choice
        property var values: []
        property var names: []
        property string value
        signal picked(string value)
        TComboBox {
            width: parent.width
            model: choice.names
            currentIndex: choice.values.indexOf(choice.value)
            onModelChanged: currentIndex = Qt.binding(() => choice.values.indexOf(choice.value))
            onActivated: {
                choice.picked(choice.values[currentIndex])
                currentIndex = Qt.binding(() => choice.values.indexOf(choice.value))
            }
            Accessible.name: choice.label
        }
    }
    component VoiceChoice: Choice {
        property var labels: []
        values: [""].concat(labels)
        names: [qsTr("Read4U's audiobook voice")].concat(labels.map(v => Read4U.describe(v)))
    }

    TButton { visible: !root.open; text: qsTr("Make or change a preset…"); onClicked: { root.pick(null); root.open = true } }
    ColumnLayout {
        Layout.fillWidth: true
        visible: root.open
        spacing: Theme.spacing
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("A preset is a voice for each language and a quality under one name. You choose it for a book like a voice.")
        }
        Choice {
            label: qsTr("Preset")
            values: [""].concat(root.presets.map(p => p.name))
            names: [qsTr("New preset")].concat(root.presets.map(p => Read4U.describe("preset:" + p.name)))
            value: root.preset ? root.preset.name : ""
            onPicked: value => root.pick(root.presets.find(p => p.name === value) || null)
        }
        SettingRow {
            visible: !root.preset
            label: qsTr("Name")
            // What Read4U takes as a name. The letters themselves, since QRegularExpression has no \u codes.
            TField { id: nameField; width: parent.width; maximumLength: 40; validator: RegularExpressionValidator { regularExpression: /[\wÀ-ɏ][\wÀ-ɏ -]*/ } Accessible.name: qsTr("Name") }
        }
        VoiceChoice { label: qsTr("English books"); labels: root.about.en || []; value: root.en; onPicked: value => root.en = value }
        VoiceChoice { label: qsTr("German books"); labels: root.about.de || []; value: root.de; onPicked: value => root.de = value }
        Choice {
            label: qsTr("Quality")
            values: root.qualities
            names: [qsTr("Best, takes longest"), qsTr("Balanced"), qsTr("Fast"), qsTr("Automatic")]
            value: root.quality
            onPicked: value => root.quality = value
        }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton {
                primary: true
                enabled: root.name.length > 0
                text: qsTr("Save preset")
                onClicked: { root.saved({ name: root.name, quality: root.quality, en: root.en, de: root.de }); nameField.clear(); root.open = false }
            }
            TButton { visible: root.preset !== null && root.preset.own; text: qsTr("Remove preset"); onClicked: { root.removed(root.preset.name); root.open = false } }
            TButton { text: qsTr("Cancel"); onClicked: root.open = false }
        }
    }
}
