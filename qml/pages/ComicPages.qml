// ComicPages: the pages of the open comic, one at a time. Swipe, tap the left or right edge, use the
// arrow keys or the wheel to turn; pinch, double-tap or Ctrl+wheel to zoom, drag to look around.
// Pages much taller than wide (vertical strips) fill the width and scroll down instead.
import QtQuick
import QtQuick.Controls
import Tympanicz

ListView {
    id: list
    property real zoom: 1
    readonly property real maxZoom: 6
    signal zoomRequested(real z, point at)

    // at: the spot that stays put, in this view. The middle if left out.
    function zoomTo(z, at) { zoomRequested(Math.max(1, Math.min(maxZoom, z)), at || Qt.point(width / 2, height / 2)) }
    function turn(by) {
        const to = Reader.chapter + by
        if (to >= 0 && to < count) Reader.goTo(to)
    }
    function follow() {
        if (currentIndex === Reader.chapter || Reader.chapter < 0) return
        const far = Math.abs(currentIndex - Reader.chapter) > 1
        currentIndex = Reader.chapter
        if (far) positionViewAtIndex(currentIndex, ListView.SnapPosition)
    }

    orientation: ListView.Horizontal
    snapMode: ListView.SnapOneItem
    highlightRangeMode: ListView.StrictlyEnforceRange
    preferredHighlightBegin: 0
    preferredHighlightEnd: 0
    highlightMoveDuration: Motion.reduce ? 0 : Motion.durMedium
    highlightMoveVelocity: -1
    boundsBehavior: Flickable.StopAtBounds
    cacheBuffer: Math.max(0, width)   // the next page is ready before it is turned to
    clip: true
    model: Reader.pages
    onModelChanged: zoom = 1
    onMovementEnded: if (currentIndex !== Reader.chapter) Reader.goTo(currentIndex)
    onWidthChanged: Qt.callLater(() => positionViewAtIndex(currentIndex, ListView.SnapPosition))
    Connections { target: Reader; function onChapterChanged() { list.follow() } }

    // The arrow keys skip in the audiobook everywhere else (Main.qml); here they turn pages.
    readonly property var keyTurns: ({ [Qt.Key_Left]: -1, [Qt.Key_PageUp]: -1, [Qt.Key_Right]: 1, [Qt.Key_PageDown]: 1 })
    onVisibleChanged: if (visible) forceActiveFocus()
    Component.onCompleted: { if (visible) forceActiveFocus(); follow() }
    Keys.onShortcutOverride: (e) => e.accepted = !e.modifiers && e.key in keyTurns
    Keys.onPressed: (e) => { if (!e.modifiers && e.key in keyTurns) { turn(keyTurns[e.key]); e.accepted = true } }

    delegate: Flickable {
        id: page
        required property int index
        required property string modelData
        readonly property bool current: ListView.isCurrentItem
        readonly property bool strip: image.implicitHeight > image.implicitWidth * 2.5
        readonly property real fit: image.implicitWidth <= 0 ? 0
            : strip ? width / image.implicitWidth : Math.min(width / image.implicitWidth, height / image.implicitHeight)
        width: list.width
        height: list.height
        contentWidth: Math.max(width, image.width)
        contentHeight: Math.max(height, image.height)
        // A zoomed page dragged well past its side turns to the next one.
        boundsBehavior: Flickable.DragOverBounds
        onDragEnded: if (Math.abs(horizontalOvershoot) > width / 8) list.turn(Math.sign(horizontalOvershoot))
        interactive: contentWidth > width + 1 || contentHeight > height + 1
        ScrollBar.vertical: ScrollBar {}
        onCurrentChanged: if (current) { contentY = 0; contentX = 0 }

        Connections {
            target: list
            enabled: page.current
            function onZoomRequested(z, at) {
                const fx = (page.contentX + at.x) / page.contentWidth, fy = (page.contentY + at.y) / page.contentHeight
                list.zoom = z
                page.contentX = Math.max(0, Math.min(page.contentWidth - page.width, fx * page.contentWidth - at.x))
                page.contentY = Math.max(0, Math.min(page.contentHeight - page.height, fy * page.contentHeight - at.y))
            }
        }

        Image {
            id: image
            width: implicitWidth * page.fit * list.zoom
            height: implicitHeight * page.fit * list.zoom
            anchors.centerIn: parent
            source: page.modelData
            sourceSize.width: 2400 / Screen.devicePixelRatio   // scans can be far bigger than a phone has memory for
            asynchronous: true
            cache: false
            mipmap: true
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTr("Page %1").arg(page.index + 1)
        }
        BusyIndicator { anchors.centerIn: parent; running: image.status === Image.Loading; visible: running }
        Text {
            visible: image.status === Image.Error
            anchors.centerIn: parent
            text: qsTr("This page can't be shown")
            color: Theme.textMuted
        }

        PinchHandler {
            target: null
            onScaleChanged: (delta) => { const p = page.mapFromItem(page.contentItem, centroid.position); list.zoomTo(list.zoom * delta, p) }
        }
        TapHandler {
            onSingleTapped: (point) => {
                const x = point.position.x - page.contentX
                if (list.zoom === 1 && x < page.width / 4) list.turn(-1)
                else if (list.zoom === 1 && x > page.width * 3 / 4) list.turn(1)
            }
            onDoubleTapped: (point) => {
                const x = point.position.x - page.contentX
                if (list.zoom > 1 || (x >= page.width / 4 && x <= page.width * 3 / 4))
                    list.zoomTo(list.zoom > 1 ? 1 : 2.5, page.mapFromItem(page.contentItem, point.position))
            }
        }
    }

    WheelHandler {
        property real pending: 0
        acceptedModifiers: Qt.ControlModifier
        onWheel: (e) => list.zoomTo(list.zoom * Math.pow(1.25, e.angleDelta.y / 120), Qt.point(e.x, e.y))
    }
    WheelHandler {
        property real pending: 0
        acceptedModifiers: Qt.NoModifier
        // Zoomed pages and strips scroll with the wheel.
        enabled: !!list.currentItem && !list.currentItem.interactive
        onWheel: (e) => {
            pending -= e.angleDelta.y
            if (Math.abs(pending) >= 120) { list.turn(Math.sign(pending)); pending = 0 }
        }
    }
}
