// ReaderView: full-screen EPUB reader: chapter text styled by the theme, chapter list,
// font size, previous/next chapter, read-aloud bar, and scroll position saved as you read.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Popup {
    id: reader
    parent: Overlay.overlay
    x: 0; y: 0
    width: parent.width
    height: parent.height
    modal: true
    visible: Reader.open || Reader.busy
    closePolicy: Popup.CloseOnEscape
    onClosed: { ReadAloud.stop(); Reader.close() }
    padding: 0
    background: Rectangle { color: Theme.background }

    property int textSize: 18
    Component.onCompleted: textSize = Math.max(12, Theme.fontSize + 4)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 52
            color: Theme.surface
            RowLayout {
                anchors.fill: parent
                anchors.margins: Theme.spacing
                IconButton { iconName: "x"; tip: qsTr("Close"); onClicked: reader.close() }
                Text { Layout.fillWidth: true; text: Reader.title; color: Theme.text; font.bold: true; elide: Text.ElideRight }
                TComboBox {
                    Layout.preferredWidth: Math.min(320, reader.width / 3)
                    model: Reader.chapters
                    currentIndex: Reader.chapter
                    onActivated: Reader.goTo(currentIndex, 0)
                }
                IconButton { iconName: "a-arrow-down"; onClicked: reader.textSize = Math.max(10, reader.textSize - 1) }
                IconButton { iconName: "a-arrow-up"; onClicked: reader.textSize = Math.min(36, reader.textSize + 1) }
                TButton { text: qsTr("Make audiobook"); onClicked: makeDialog.open() }
                TButton {
                    visible: ReadAloud.available
                    iconName: ReadAloud.speaking || ReadAloud.paused ? "square" : "volume-2"
                    text: ReadAloud.speaking || ReadAloud.paused ? qsTr("Stop") : qsTr("Listen")
                    primary: ReadAloud.speaking
                    onClicked: ReadAloud.speaking || ReadAloud.paused ? ReadAloud.stop() : ReadAloud.start(flick.fraction)
                }
            }
        }

        BusyIndicator { Layout.alignment: Qt.AlignCenter; running: Reader.busy; visible: Reader.busy }
        Text { visible: Reader.error.length > 0; text: Reader.error; color: Theme.textMuted; Layout.alignment: Qt.AlignHCenter }

        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: body.height + 80
            ScrollBar.vertical: ScrollBar {}
            readonly property real fraction: contentHeight > height ? contentY / (contentHeight - height) : 0
            onMovementEnded: Reader.savePosition(fraction)
            Connections {
                target: Reader
                function onChapterChanged() {
                    Qt.callLater(() => flick.contentY = Math.max(0, (flick.contentHeight - flick.height) * Reader.startFraction))
                }
            }
            Text {
                id: body
                x: Math.max(Theme.spacing * 2, (flick.width - width) / 2)
                y: Theme.spacing * 3
                width: Math.min(flick.width - Theme.spacing * 4, 760)
                text: Reader.html
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                color: Theme.text
                linkColor: Theme.accent
                font.pixelSize: reader.textSize
                lineHeight: 1.35
            }
        }

        Rectangle {   // read-aloud bar: what's being said, pause, speed, voice
            visible: ReadAloud.speaking || ReadAloud.paused
            Layout.fillWidth: true
            implicitHeight: aloud.implicitHeight + Theme.spacing * 2
            color: Theme.surface
            ColumnLayout {
                id: aloud
                anchors.fill: parent
                anchors.margins: Theme.spacing
                Text { Layout.fillWidth: true; text: ReadAloud.sentence; color: Theme.accent; wrapMode: Text.Wrap; maximumLineCount: 3; elide: Text.ElideRight }
                RowLayout {
                    Layout.fillWidth: true
                    IconButton { iconName: ReadAloud.paused ? "play" : "pause"; onClicked: ReadAloud.paused ? ReadAloud.resume() : ReadAloud.pause() }
                    Text { text: qsTr("Speed %1×").arg(ReadAloud.speed.toFixed(2)); color: Theme.textMuted }
                    Seekbar { Layout.fillWidth: true; from: 0.5; to: 2.0; stepSize: 0.05; value: ReadAloud.speed; onMoved: ReadAloud.speed = value }
                    TComboBox {
                        visible: ReadAloud.voices.length > 1
                        Layout.preferredWidth: Math.min(260, reader.width / 3)
                        model: ReadAloud.voices
                        currentIndex: ReadAloud.voice
                        onActivated: ReadAloud.voice = currentIndex
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.spacing
            TButton { text: qsTr("‹ Previous"); enabled: Reader.chapter > 0; onClicked: Reader.goTo(Reader.chapter - 1, 0) }
            Item { Layout.fillWidth: true }
            Text {
                text: Reader.chapters.length ? qsTr("%1 of %2").arg(Reader.chapter + 1).arg(Reader.chapters.length) : ""
                color: Theme.textMuted
            }
            Item { Layout.fillWidth: true }
            TButton { text: qsTr("Next ›"); primary: true; enabled: Reader.chapter < Reader.chapters.length - 1; onClicked: Reader.goTo(Reader.chapter + 1, 0) }
        }
    }
    AudiobookDialog { id: makeDialog }
}
