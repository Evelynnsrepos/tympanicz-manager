// AudiobookDialog: turn the open ebook into an offline audiobook: pick the voice engine (system or
// a local Piper model), start/cancel, and follow progress. The result appears under Downloads.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent.width - 32, 560)
    modal: true
    padding: Theme.spacing * 2
    background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        Text { text: qsTr("Make an audiobook"); color: Theme.text; font.bold: true; font.pixelSize: Theme.fontSize * 1.3 }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("Every chapter of \"%1\" is spoken and saved on this device. It shows up under Downloads with chapters, ready to play offline.").arg(Reader.title)
        }
        RowLayout {
            TCheckBox {
                autoExclusive: true
                text: qsTr("System voice")
                enabled: AudiobookMaker.systemVoiceCanSave
                checked: AudiobookMaker.engine !== "piper"
                onClicked: AudiobookMaker.engine = "system"
            }
            TCheckBox {
                autoExclusive: true
                text: qsTr("Piper (natural, local)")
                checked: AudiobookMaker.engine === "piper"
                onClicked: AudiobookMaker.engine = "piper"
            }
        }
        GridLayout {
            visible: AudiobookMaker.engine === "piper"
            Layout.fillWidth: true
            columns: 3
            Text { text: qsTr("Piper program"); color: Theme.text }
            TField { Layout.fillWidth: true; text: AudiobookMaker.piperPath; onEditingFinished: AudiobookMaker.piperPath = text }
            TButton { text: qsTr("Browse…"); onClicked: programDialog.open() }
            Text { text: qsTr("Voice model"); color: Theme.text }
            TField { Layout.fillWidth: true; text: AudiobookMaker.piperModel; placeholderText: "en_US-amy-medium.onnx"; onEditingFinished: AudiobookMaker.piperModel = text }
            TButton { text: qsTr("Browse…"); onClicked: modelDialog.open() }
            Text {
                Layout.columnSpan: 3
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: qsTr("Get Piper and voices (an .onnx file plus its .onnx.json) from github.com/rhasspy/piper. Everything runs on your computer.")
            }
        }
        ProgressBar { Layout.fillWidth: true; visible: AudiobookMaker.busy; value: AudiobookMaker.progress }
        Text { Layout.fillWidth: true; wrapMode: Text.Wrap; visible: AudiobookMaker.status.length > 0; text: AudiobookMaker.status; color: Theme.textMuted }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            TButton { text: AudiobookMaker.busy ? qsTr("Cancel") : qsTr("Close"); onClicked: AudiobookMaker.busy ? AudiobookMaker.cancel() : dlg.close() }
            TButton { text: qsTr("Start"); primary: true; enabled: !AudiobookMaker.busy; onClicked: AudiobookMaker.make() }
        }
    }

    FileDialog { id: programDialog; title: qsTr("Piper program"); onAccepted: AudiobookMaker.piperPath = selectedFile.toString() }
    FileDialog { id: modelDialog; title: qsTr("Piper voice model"); nameFilters: [qsTr("Piper voices (*.onnx)")]; onAccepted: AudiobookMaker.piperModel = selectedFile.toString() }
}
