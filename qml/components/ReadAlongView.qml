// ReadAlongView: the text of the audiobook chapter being read (docs/READ-ALONG.md). The current sentence is lit and
// kept in view; tapping one goes there. Scrolling by hand stops following until "Back to now" is pressed or a
// sentence is tapped. Shown by the desktop's NowPlayingPanel and the phone's NowPlayingSheet.
import QtQuick
import QtQuick.Controls
import Tympanicz

Item {
    id: view
    property bool following: true
    readonly property bool touched: finger.active   // so a sheet around it doesn't take the swipe
    PointHandler { id: finger }

    function follow() {
        if (visible && following && ReadAlong.current >= 0)
            list.positionViewAtIndex(ReadAlong.current, ListView.Center)
    }
    onVisibleChanged: { following = true; Qt.callLater(follow) }
    onHeightChanged: Qt.callLater(follow)
    Connections {
        target: ReadAlong
        function onCurrentChanged() { Qt.callLater(view.follow) }
        function onLinesChanged() { view.following = true }
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: note.visible ? note.bottom : parent.top; bottom: parent.bottom }
        clip: true
        spacing: Theme.spacing * 0.2
        model: ReadAlong.lines
        // The mouse wheel moves it without a drag.
        onMovementStarted: view.following = false
        WheelHandler { onWheel: (event) => { view.following = false; event.accepted = false } }
        ScrollBar.vertical: ScrollBar { onPressedChanged: if (pressed) view.following = false }
        delegate: Text {
            id: line
            required property string modelData
            required property int index
            readonly property bool now: index === ReadAlong.current
            width: ListView.view.width - Theme.spacing
            topPadding: Theme.spacing * 0.35
            bottomPadding: Theme.spacing * 0.35
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: modelData
            color: now ? Theme.accent : index < ReadAlong.current ? Theme.textMuted : Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize * 1.25
            Behavior on color { ColorAnimation { duration: Motion.durShort } }
            Accessible.role: Accessible.Button
            Accessible.name: text
            Accessible.onPressAction: line.go()
            function go() { ReadAlong.seek(index); view.following = true; Qt.callLater(view.follow) }
            TapHandler { onTapped: line.go() }
        }
    }
    Text {
        id: note
        width: parent.width
        bottomPadding: Theme.spacing * 0.5
        visible: ReadAlong.estimated && list.count > 0
        wrapMode: Text.Wrap
        text: qsTr("The highlight is estimated for this chapter and can be a few seconds off.")
        color: Theme.textMuted
        font.pixelSize: Theme.fontSize * 0.85
    }
    Text {
        anchors.centerIn: parent
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        visible: list.count === 0
        text: ReadAlong.loading ? qsTr("Loading…") : qsTr("No text for this chapter")
        color: Theme.textMuted
    }
    TButton {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Theme.spacing * 0.5 }
        visible: !view.following && list.count > 0 && ReadAlong.current >= 0
        text: qsTr("Back to now")
        onClicked: { view.following = true; view.follow() }
    }
}
