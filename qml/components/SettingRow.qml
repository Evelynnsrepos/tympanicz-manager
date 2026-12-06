// SettingRow: one settings line, a muted label and its controls. Wide windows put the label on the
// left (200 px) and the controls beside it; narrow sections (phones, tablets) put the label above. The controls wrap like
// words, so a row of chips, buttons or checkboxes never runs past the screen edge. Give a field or
// slider `width: parent.width` to take a whole line.
import QtQuick
import QtQuick.Layouts
import Tympanicz

GridLayout {
    id: row
    property alias label: name.text
    default property alias controls: box.data
    // Stacked when the section is narrow (phones, and tablets beside the section list).
    readonly property bool stacked: !parent || parent.width < 520
    Layout.fillWidth: true
    columns: stacked ? 1 : 2
    columnSpacing: Theme.spacing
    rowSpacing: Theme.spacing * 0.5
    Text {
        id: name
        visible: !row.stacked || text.length > 0
        color: Theme.textMuted
        wrapMode: Text.Wrap
        Layout.preferredWidth: row.stacked ? -1 : 200
        Layout.fillWidth: row.stacked
        Layout.alignment: Qt.AlignVCenter
    }
    Flow {
        id: box
        Layout.fillWidth: true
        Layout.preferredWidth: 0   // take the room that is left, never the unwrapped width
        spacing: Theme.spacing * 0.6
    }
}
