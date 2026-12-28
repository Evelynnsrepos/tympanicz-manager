// VoiceStatus: the status line of the voice programs (Read4U, Piper). When it carries the Flatpak command that
// allows them (HostProgram.h), the command gets a box and a Copy button, with what it does and the way through Flatseal.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: root
    property string text: ""
    property color color: Theme.textMuted
    readonly property string command: (text.match(/flatpak override .+$/) || [""])[0]
    readonly property bool help: command.length > 0
    spacing: Theme.spacing

    component Line: Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: Theme.textMuted
    }
    component CopyBox: RowLayout {
        id: line
        property alias text: field.text
        property bool copied: false
        Layout.fillWidth: true
        spacing: Theme.spacing
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: field.implicitHeight + Theme.spacing * 2
            radius: Theme.radiusSmall
            color: Theme.surfaceAlt
            border.color: Theme.border
            TextEdit {
                id: field
                anchors { fill: parent; margins: Theme.spacing }
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                color: Theme.text
                selectionColor: Theme.accent
                selectedTextColor: Theme.accentText
                font.family: "monospace"
                font.pixelSize: Theme.fontSize
            }
        }
        TButton {
            text: line.copied ? qsTr("Copied") : qsTr("Copy")
            onClicked: { field.selectAll(); field.copy(); field.deselect(); line.copied = true; reset.restart() }
            Accessible.name: qsTr("Copy %1").arg(field.text)
            Timer { id: reset; interval: 2000; onTriggered: line.copied = false }
        }
    }

    Line { text: root.help ? root.text.slice(0, -root.command.length).trim() : root.text; color: root.color }
    CopyBox { visible: root.help; text: root.command }
    Line {
        visible: root.help
        color: Theme.text
        font.bold: true
        text: Tray.closeToTray ? qsTr("Already allowed it? It only works after a restart: choose Quit in the tray icon's menu, then open Tympanicz again.")
                               : qsTr("Already allowed it? It only works after a restart: close Tympanicz, then open it again.")
    }
    Line {
        visible: root.help
        text: qsTr("\"flatpak override\" changes an app's permissions, \"--user\" only for you. \"--talk-name=org.freedesktop.Flatpak\" lets Tympanicz start programs outside its sandbox. That means any program on your computer, not only Read4U and Piper.")
    }
    Line {
        visible: root.help
        color: root.color
        text: qsTr("Or without a terminal: open Flatseal (in your software center), choose Tympanicz, and under Session Bus > Talks add this entry. Then restart Tympanicz.")
    }
    CopyBox { visible: root.help; text: "org.freedesktop.Flatpak" }
}
