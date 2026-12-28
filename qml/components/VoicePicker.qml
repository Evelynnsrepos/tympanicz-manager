// VoicePicker: chooses one of Read4U's presets ("Best quality", "Fast", the user's own) or voices, or leaves it to
// Read4U ("" = its audiobook voice). A voice that is chosen but not there any more is still shown.
import QtQuick
import Tympanicz

SettingRow {
    id: root
    property var voices: []
    property string voice
    signal picked(string voice)
    readonly property var options: [""].concat(voices).concat(voice && voices.indexOf(voice) < 0 ? [voice] : [])

    label: qsTr("Read4U voice")
    TComboBox {
        width: parent.width
        model: root.options.map(v => v ? Read4U.describe(v) : qsTr("Read4U's own choice"))
        currentIndex: root.options.indexOf(root.voice)
        onModelChanged: currentIndex = Qt.binding(() => root.options.indexOf(root.voice))
        onActivated: {
            root.picked(root.options[currentIndex])
            currentIndex = Qt.binding(() => root.options.indexOf(root.voice))
        }
        Accessible.name: root.label
    }
}
