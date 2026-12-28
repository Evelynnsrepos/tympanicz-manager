// ReaderContent: the reader itself. EPUBs: chapter text styled by the theme, chapter list, font size,
// previous/next chapter, the read-aloud bar, and the scroll position saved as you read. Comics: the
// pages (ComicPages) with zoom and a page slider.
// The desktop shows it as the Stage's east station, phones in ReaderView. Waves and glow stay off.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: reader
    signal closeRequested()
    color: Theme.background

    readonly property bool compact: Ui.windowClass === "compact"
    readonly property bool comic: Reader.pages.length > 0
    property int textSize: 18
    Component.onCompleted: textSize = Math.max(12, Theme.fontSize + 4)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: reader.compact && !reader.comic ? 120 : 52
            color: Theme.surface
            GridLayout {   // phones: the chapters in a second row, the buttons without their words
                columns: 7
                anchors.fill: parent
                anchors.margins: Theme.spacing
                IconButton { Layout.row: 0; Layout.column: 0; iconName: "x"; tip: qsTr("Close"); onClicked: reader.closeRequested() }
                Text { Layout.row: 0; Layout.column: 1; Layout.fillWidth: true; text: Reader.title; color: Theme.text; font.bold: true; elide: Text.ElideRight }
                TComboBox {
                    visible: !reader.comic
                    Layout.row: reader.compact ? 1 : 0
                    Layout.column: reader.compact ? 0 : 2
                    Layout.columnSpan: reader.compact ? 7 : 1
                    Layout.fillWidth: reader.compact
                    Layout.preferredWidth: reader.compact ? -1 : Math.min(320, reader.width / 3)
                    model: Reader.chapters
                    currentIndex: Reader.chapter
                    onActivated: Reader.goTo(currentIndex, 0)
                }
                IconButton { Layout.row: 0; Layout.column: 3; iconName: reader.comic ? "minus" : "a-arrow-down"; tip: reader.comic ? qsTr("Smaller") : qsTr("Smaller text"); Accessible.name: tip
                    enabled: !reader.comic || pages.zoom > 1; opacity: enabled ? 1 : 0.4
                    onClicked: reader.comic ? pages.zoomTo(pages.zoom / 1.25) : reader.textSize = Math.max(10, reader.textSize - 1) }
                IconButton { Layout.row: 0; Layout.column: 4; iconName: reader.comic ? "plus" : "a-arrow-up"; tip: reader.comic ? qsTr("Bigger") : qsTr("Bigger text"); Accessible.name: tip
                    enabled: !reader.comic || pages.zoom < pages.maxZoom; opacity: enabled ? 1 : 0.4
                    onClicked: reader.comic ? pages.zoomTo(pages.zoom * 1.25) : reader.textSize = Math.min(36, reader.textSize + 1) }
                TButton { visible: !reader.comic; Layout.row: 0; Layout.column: 5; iconName: reader.compact ? "book-headphones" : ""; text: reader.compact ? "" : qsTr("Make audiobook"); Accessible.name: qsTr("Make audiobook"); onClicked: makeDialog.open() }
                TButton {
                    readonly property string label: ReadAloud.speaking || ReadAloud.paused ? qsTr("Stop") : qsTr("Listen")
                    Layout.row: 0
                    Layout.column: 6
                    Accessible.name: label
                    visible: ReadAloud.available && !reader.comic
                    iconName: ReadAloud.speaking || ReadAloud.paused ? "square" : "volume-2"
                    text: reader.compact ? "" : label
                    primary: ReadAloud.speaking
                    onClicked: ReadAloud.speaking || ReadAloud.paused ? ReadAloud.stop() : ReadAloud.start(flick.fraction)
                }
            }
        }

        BusyIndicator { Layout.alignment: Qt.AlignCenter; running: Reader.busy; visible: Reader.busy }
        Text { visible: Reader.error.length > 0; text: Reader.error; color: Theme.textMuted
               Layout.fillWidth: true; Layout.margins: Theme.spacing; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap }

        ComicPages {
            id: pages
            visible: reader.comic
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        Flickable {
            id: flick
            visible: !reader.comic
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

        RowLayout {   // comics: page slider
            visible: reader.comic
            Layout.fillWidth: true
            Layout.margins: Theme.spacing
            spacing: Theme.spacing
            IconButton { iconName: "chevron-left"; tip: qsTr("Previous page"); enabled: Reader.chapter > 0; opacity: enabled ? 1 : 0.4; onClicked: Reader.goTo(Reader.chapter - 1) }
            Seekbar {
                id: slider
                Layout.fillWidth: true
                from: 0; to: Math.max(1, Reader.pages.length - 1); stepSize: 1; snapMode: Slider.SnapAlways
                live: true
                value: Reader.chapter
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Page")
                onPressedChanged: if (!pressed) { Reader.goTo(value); value = Qt.binding(() => Reader.chapter) }
            }
            Text { text: qsTr("%1 of %2").arg((slider.pressed ? slider.value : Reader.chapter) + 1).arg(Reader.pages.length); color: Theme.textMuted }
            IconButton { iconName: "chevron-right"; tip: qsTr("Next page"); enabled: Reader.chapter < Reader.pages.length - 1; opacity: enabled ? 1 : 0.4; onClicked: Reader.goTo(Reader.chapter + 1) }
        }

        RowLayout {
            visible: !reader.comic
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
