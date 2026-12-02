// SettingsPage: theme choice, playback skip amounts, download storage, accounts, and the
// local Tympanicz profile with GDPR export / delete-all.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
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
        RowLayout {
            Label2 { text: qsTr("Crossfade between songs (seconds, 0 = off)") }
            SpinBox { from: 0; to: 12; value: Player.songCrossfade; editable: true; onValueModified: Player.songCrossfade = value }
        }
        CheckBox {
            text: qsTr("Lower music while an audiobook, podcast or read-aloud is speaking")
            checked: Mixer.duck
            onToggled: Mixer.duck = checked
            contentItem: Text { leftPadding: parent.indicator.width + 4; text: parent.text; color: Theme.text; verticalAlignment: Text.AlignVCenter }
        }
        RowLayout {
            visible: Mixer.duck
            Label2 { text: qsTr("Music volume while speech plays (%)") }
            SpinBox { from: 0; to: 100; stepSize: 5; value: Math.round(Mixer.duckLevel * 100); editable: true; onValueModified: Mixer.duckLevel = value / 100 }
        }

        Heading { text: qsTr("Audio cleanup") }
        Repeater {
            model: [
                ["pitchCorrection", qsTr("Keep voices natural when changing speed (no chipmunk effect)")],
                ["voice", qsTr("Clearer voice: cut rumble and boxiness, lift speech")],
                ["leveler", qsTr("Even out volume: quiet and loud narrators sound alike")],
                ["denoise", qsTr("Reduce hum and hiss between words")],
                ["skipSilence", qsTr("Speed through long silences")]
            ]
            CheckBox {
                required property var modelData
                visible: modelData[0] !== "pitchCorrection" || Player.cleanup.pitchCorrectionAvailable
                text: modelData[1]
                checked: Player.cleanup[modelData[0]]
                onToggled: Player.cleanup[modelData[0]] = checked
                contentItem: Text { leftPadding: parent.indicator.width + 4; text: parent.text; color: Theme.text; verticalAlignment: Text.AlignVCenter }
            }
        }

        CheckBox {
            visible: Tray.available
            text: qsTr("Keep playing in the system tray when the window is closed")
            checked: Tray.closeToTray
            onToggled: Tray.closeToTray = checked
            contentItem: Text { leftPadding: parent.indicator.width + 4; text: parent.text; color: Theme.text; verticalAlignment: Text.AlignVCenter }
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

        Heading { text: qsTr("Accounts") }
        Repeater {
            model: Abs.accounts
            RowLayout {
                required property var modelData
                required property int index
                Text { text: modelData.username + " @ " + modelData.server; color: modelData.current ? Theme.accent : Theme.text; Layout.fillWidth: true; elide: Text.ElideRight }
                TButton { text: qsTr("Switch"); visible: !modelData.current; onClicked: Abs.switchAccount(index) }
                TButton { text: qsTr("Sign out"); visible: modelData.current; onClicked: { Player.stop(); Abs.logout() } }
            }
        }
        TButton { text: qsTr("Add another account"); onClicked: App.addingAccount = true }

        Heading { text: qsTr("Your Tympanicz profile") }
        RowLayout {
            Label2 { text: qsTr("Name") }
            TField { text: Profile.name; placeholderText: qsTr("Optional"); Layout.fillWidth: true; onEditingFinished: Profile.name = text }
        }
        Text {
            text: qsTr("Stored on this device (and on your own sync server if you link one). Nothing is sent to the Tympanicz project. Profile id: %1").arg(Profile.id)
            color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        RowLayout {
            spacing: Theme.spacing
            TButton { text: qsTr("Export my data…"); onClicked: exportDataDialog.open() }
            TButton { text: qsTr("Delete all my data…"); onClicked: deleteDialog.open() }
        }
        Text { visible: Profile.status.length > 0; text: Profile.status; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }

        Heading { text: qsTr("Sync server") }
        SyncSettings { Layout.fillWidth: true }
    }

    FileDialog {
        id: exportDataDialog
        title: qsTr("Export my data")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("JSON (*.json)")]
        onAccepted: Profile.exportData(selectedFile)
    }
    Dialog {
        id: deleteDialog
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Delete all my data?")
        standardButtons: Dialog.Cancel | Dialog.Yes
        palette.window: Theme.surface
        palette.windowText: Theme.text
        Text {
            width: 360
            wrapMode: Text.Wrap
            color: Theme.text
            text: qsTr("This removes your profile, settings, themes, downloads, saved logins and unsynced progress from this device, then closes Tympanicz. Data on your servers is not touched.")
        }
        onAccepted: App.deleteAllData()
    }
}
