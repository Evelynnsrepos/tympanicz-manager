// SettingsPage: theme choice, playback skip amounts, download storage, account.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

ScrollView {
    id: page
    clip: true
    contentWidth: availableWidth

    component Heading: Text { color: Theme.text; font.pixelSize: Theme.fontSize * 1.2; font.bold: true; Layout.topMargin: Theme.spacing * 2 }
    component Label2: Text { color: Theme.textMuted; Layout.preferredWidth: 220 }

    ColumnLayout {
        width: page.availableWidth
        spacing: Theme.spacing

        Text { text: qsTr("Settings"); color: Theme.text; font.pixelSize: Theme.fontSize * 1.5; font.bold: true }

        Heading { text: qsTr("Appearance") }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            Repeater {
                model: Theme.available
                TButton {
                    required property var modelData
                    text: modelData.name
                    primary: Theme.path === modelData.path
                    onClicked: Theme.load(modelData.path)
                }
            }
        }
        ThemeEditor { Layout.fillWidth: true; Layout.topMargin: Theme.spacing }

        Heading { text: qsTr("Playback") }
        RowLayout {
            Label2 { text: qsTr("Skip back (seconds)") }
            SpinBox { from: 1; to: 600; value: Player.skipBackSeconds; editable: true; onValueModified: Player.skipBackSeconds = value }
        }
        RowLayout {
            Label2 { text: qsTr("Skip forward (seconds)") }
            SpinBox { from: 1; to: 600; value: Player.skipForwardSeconds; editable: true; onValueModified: Player.skipForwardSeconds = value }
        }
        RowLayout {
            Label2 { text: qsTr("Sleep timer fade (seconds)") }
            SpinBox { from: 0; to: 60; value: Player.sleep.fadeSeconds; editable: true; onValueModified: Player.sleep.fadeSeconds = value }
        }

        Heading { text: qsTr("Downloads") }
        RowLayout {
            Label2 { text: qsTr("Storage limit (MB, 0 = none)") }
            SpinBox { from: 0; to: 1000000; stepSize: 1024; value: Downloads.storageLimitMb; editable: true; onValueModified: Downloads.storageLimitMb = value }
        }
        CheckBox {
            text: qsTr("Delete downloads when finished")
            checked: Downloads.autoDeleteFinished
            onToggled: Downloads.autoDeleteFinished = checked
            contentItem: Text { leftPadding: parent.indicator.width + 4; text: parent.text; color: Theme.text; verticalAlignment: Text.AlignVCenter }
        }

        Heading { text: qsTr("Account") }
        Text { text: Abs.username + " @ " + Abs.serverUrl; color: Theme.textMuted }
        TButton { text: qsTr("Sign out"); onClicked: { Player.stop(); Abs.logout() } }
    }
}
