// PageScaffold: the one page frame (law S3, docs/UI-PLAN.md §3): title and subtitle, page tabs,
// the wave zone, an optional toolbar, then the content. The header scrolls away with the content
// and leaves a compact header (title at Heading 2 plus the tabs) pinned at the top.
// Content: put the page's scrolling view inside and point `flickable` at it. Without a flickable
// (pages whose sections scroll on their own) the header stays and the content starts below it.
import QtQuick
import Tympanicz

Item {
    id: page
    property string title
    property string subtitle
    property var tabs: []               // LineTabs model: [[key, label], ...]
    property var currentTab
    signal tabActivated(var key)
    property Component toolbar: null    // search / sort / filter / play row, and chips
    property Flickable flickable: null  // the content's view; its topMargin becomes headerHeight
    default property alias content: body.data

    readonly property bool compact: Ui.windowClass === "compact"
    readonly property real headerHeight: header.implicitHeight
    // How far the content has scrolled from its top (ListView/GridView origins included).
    readonly property real scrolled: flickable ? Math.max(0, flickable.contentY - flickable.originY + flickable.topMargin) : 0
    readonly property bool pinned: scrolled > titleBlock.y + titleBlock.height

    Item { id: body; anchors.fill: parent; anchors.topMargin: page.flickable ? 0 : page.headerHeight }

    Binding { target: page.flickable; property: "topMargin"; value: page.headerHeight; when: page.flickable !== null }
    // When the header grows (tabs or toolbar load) or the content arrives while the first row is
    // still in view, move to the very top so the whole header shows.
    onHeaderHeightChanged: Qt.callLater(page.keepTop)
    onFlickableChanged: Qt.callLater(page.keepTop)
    Connections { target: page.flickable; function onOriginYChanged() { Qt.callLater(page.keepTop) } }
    function keepTop() {
        if (flickable && flickable.contentY - flickable.originY < Theme.spacing)
            flickable.contentY = flickable.originY - flickable.topMargin
    }

    Column {
        id: header
        width: page.width
        y: -Math.min(page.scrolled, height)
        spacing: Theme.spacing * 0.6

        // Phones: the page's own sections as tall tabs above the title.
        LineTabs {
            visible: page.compact && page.tabs.length > 0
            width: parent.width
            level: 2
            model: page.tabs
            current: page.currentTab
            onActivated: (key) => page.tabActivated(key)
        }
        Item {
            id: titleBlock
            width: parent.width
            implicitHeight: Math.max(titleCol.implicitHeight, wideTabs.visible ? wideTabs.implicitHeight : 0)
            Grid {   // the subtitle stands below the title, or beside it on a phone held sideways
                id: titleCol
                readonly property real room: page.width - (wideTabs.visible ? Math.min(wideTabs.implicitWidth, page.width * 0.6) + Theme.spacing * 3 : 0)
                columns: Ui.low ? 2 : 1
                columnSpacing: Theme.spacing * 1.5
                verticalItemAlignment: Grid.AlignVCenter
                Heading { id: titleText; level: 1; text: page.title; width: Math.min(implicitWidth, page.width) }
                Heading { level: 3; text: page.subtitle; visible: text.length > 0; bottomPadding: Ui.low ? 0 : Theme.spacing * 0.4
                          width: Math.min(implicitWidth, Ui.low ? titleCol.room - titleText.width - titleCol.columnSpacing : page.width) }
            }
            LineTabs {
                id: wideTabs
                visible: !page.compact && page.tabs.length > 0
                anchors { right: parent.right; bottom: titleCol.bottom; bottomMargin: Ui.low ? 0 : Theme.spacing * 0.6 }
                width: Math.min(implicitWidth, parent.width - titleCol.width - Theme.spacing * 3)
                level: 2
                model: page.tabs
                current: page.currentTab
                onActivated: (key) => page.tabActivated(key)
            }
        }
        WaveZone {
            width: parent.width
            height: visible ? (Theme.band === "ticker" ? Theme.spacing * 2.8 : Theme.spacing * 4) : 0
            visible: on && !Ui.low && (Theme.waveZone === "header" || Theme.waveZone === "both")
            text: page.title
        }
        Loader {
            width: parent.width
            active: page.toolbar !== null
            visible: active   // an emptied Loader keeps its height
            sourceComponent: page.toolbar
        }
        Item { width: 1; height: Theme.spacing * 0.6 }
    }

    // Compact header: slides in from the top once the title has scrolled away.
    Wipe {
        width: page.width
        height: pinnedRow.implicitHeight + Theme.spacing * 1.2
        shown: page.pinned
        edge: "top"
        Rectangle { anchors.fill: parent; radius: Theme.radiusSmall; color: Theme.surface }
        Row {
            id: pinnedRow
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: Theme.spacing }
            spacing: Theme.spacing * 2
            Heading { level: 2; text: page.title; anchors.verticalCenter: parent.verticalCenter }
            LineTabs {
                visible: page.tabs.length > 0
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, pinnedRow.width - x)
                level: 3
                model: page.tabs
                current: page.currentTab
                onActivated: (key) => page.tabActivated(key)
            }
        }
    }
}
