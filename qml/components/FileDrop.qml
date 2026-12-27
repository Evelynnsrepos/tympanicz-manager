// FileDrop: dropping files anywhere on the window adds them to the libraries (AddFiles). Covers the window: shows
// where to let go while files are dragged over it, then opens the "Add files" sheet, and says how it went if the
// sheet was closed in the meantime. The + buttons in Library and My music open the same sheet through Nav.addFiles.
import QtQuick
import QtQuick.Dialogs
import Tympanicz

DropArea {
    id: area
    // Flatpak: file managers hand sandboxed apps a key for the files instead of their paths.
    readonly property string portal: "application/vnd.portal.filetransfer"

    onEntered: drag => { drag.accepted = drag.hasUrls || drag.formats.includes(portal) }
    onDropped: drop => {
        AddFiles.drop(drop.urls, drop.formats.includes(portal) ? drop.getDataAsString(portal).replace(/\0+$/, "") : "")
        drop.accept(Qt.CopyAction)   // never "move": the file manager would delete the originals
        sheet.open()
    }

    Rectangle {
        anchors.fill: parent
        visible: opacity > 0
        opacity: area.containsDrag ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Motion.durShort } }
        color: Qt.alpha(Theme.background, 0.85)
        Rectangle {
            anchors { fill: parent; margins: Theme.spacing * 2 }
            color: "transparent"
            radius: Theme.radiusLarge
            border { color: Theme.accent; width: 2 }
        }
        Column {
            anchors.centerIn: parent
            width: Math.min(parent.width - Theme.spacing * 8, 480)
            spacing: Theme.spacing
            Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "plus"; size: 48; color: Theme.accent }
            Heading { width: parent.width; horizontalAlignment: Text.AlignHCenter; level: 2; text: qsTr("Drop to add") }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: qsTr("Audiobooks, PDFs and ebooks go to your library, songs to your music")
            }
        }
    }

    AddFilesSheet { id: sheet; objectName: "addFilesSheet"; onChooseRequested: files.open() }
    FileDialog {
        id: files
        title: qsTr("Choose files to add")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Audio and ebooks (%1)").arg("*.mp3 *.m4a *.m4b *.flac *.ogg *.oga *.opus *.wav *.aac *.wma *.aif *.aiff *.pdf *.epub *.mobi *.azw3 *.cbz *.cbr")]
        onAccepted: AddFiles.drop(selectedFiles)
    }
    Connections {
        target: Nav
        function onAddFilesRequested() { sheet.open() }
    }
    Connections {
        target: AddFiles
        function onFinished(added, failed) {
            if (sheet.visible) return   // its rows say it
            if (failed > 0)
                Nav.toast(qsTr("%n could not be added.", "", failed), qsTr("Show"), () => sheet.open())
            else
                Nav.toast(qsTr("Added %n. It shows up in a moment.", "", added))
        }
    }
}
