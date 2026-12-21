// ThemeLinks: Settings › Appearance › Quick look: install a theme by pasting its GitHub link, and
// update or remove the themes installed that way (docs/THEMES.md).
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    spacing: Theme.spacing

    SettingRow {
        label: qsTr("Install a theme")
        TField {
            id: link
            width: parent.width
            placeholderText: qsTr("Paste a GitHub link")
            inputMethodHints: Qt.ImhUrlCharactersOnly
            Accessible.name: qsTr("GitHub link to a theme")
            onAccepted: ThemeInstaller.install(text)
        }
        TButton { text: qsTr("Install"); enabled: !ThemeInstaller.busy && link.text.length > 0; onClicked: ThemeInstaller.install(link.text) }
        Text { width: parent.width; text: ThemeInstaller.status; textFormat: Text.PlainText; color: Theme.textMuted; wrapMode: Text.Wrap; visible: text.length > 0 }
    }
    Repeater {
        model: Theme.available.filter(t => t.source)
        SettingRow {
            id: row
            required property var modelData
            label: modelData.name
            Text { width: parent.width; text: row.modelData.repo; color: Theme.textMuted; elide: Text.ElideRight }
            TButton { text: qsTr("Update"); enabled: !ThemeInstaller.busy; onClicked: ThemeInstaller.update(row.modelData.path) }
            TButton { text: qsTr("Remove"); enabled: !ThemeInstaller.busy; onClicked: ThemeInstaller.remove(row.modelData.path) }
        }
    }
}
