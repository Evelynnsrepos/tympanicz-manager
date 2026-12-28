// AccountSettings: Settings › Account & data: the local Tympanicz profile (name, id), setting up another
// device, the sync server, and the GDPR tools: export my data, delete all my data (with a confirm).
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    spacing: Theme.spacing

    SettingRow {
        label: qsTr("Name")
        TField { text: Profile.name; placeholderText: qsTr("Optional"); width: parent.width; onEditingFinished: Profile.name = text }
    }
    Text {
        text: qsTr("Stored on this device (and on your own sync server if you link one). Nothing is sent to the Tympanicz project. Profile id: %1").arg(Profile.id)
        color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
    }
    Flow {
        Layout.fillWidth: true
        spacing: Theme.spacing
        TButton { text: qsTr("Export my data…"); onClicked: exportDataDialog.open() }
        TButton { text: qsTr("Delete all my data…"); onClicked: deleteDialog.open() }
    }
    Text { visible: Profile.status.length > 0; text: Profile.status; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }

    Heading { level: 2; text: qsTr("Your other devices"); Layout.topMargin: Theme.spacing * 2 }
    Text {
        text: qsTr("Set up your phone from your computer, or the other way round: all server logins and settings at once, with a QR code.")
        color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
    }
    TButton { text: qsTr("Set up with a code"); primary: true; onClicked: Nav.setUp() }

    Heading { level: 2; text: qsTr("Sync server"); Layout.topMargin: Theme.spacing * 2 }
    SyncSettings { Layout.fillWidth: true }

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
        parent: Overlay.overlay
        anchors.centerIn: parent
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
