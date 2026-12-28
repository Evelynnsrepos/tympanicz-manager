// WrappedRanking: the "top five" on a wrapped card: number one with a large cover (and the art next to it), the others below it.
import QtQuick
import Tympanicz

Column {
    id: ranking
    required property var rows            // [{title, author, cover, seconds, plays}]
    required property color ink
    required property color soft          // second lines
    required property real unit           // one dp of the card
    required property color spark         // the art next to the cover
    required property real artStrength
    required property int seed
    property var valueOf: row => ""       // what stands next to a title
    readonly property var first: rows[0] || {}
    readonly property bool ready: !big.loading && !Array.from({ length: others.count }, (_, i) => others.itemAt(i)).some(r => r && r.loading)
    spacing: unit * 14

    // Without the app's rounding mask, so it stays sharp at the size of the picture.
    component Art: Item {
        property string source
        property string name
        readonly property bool loading: img.status === Image.Loading
        PixelCover { anchors.fill: parent; visible: img.status !== Image.Ready; title: parent.name }
        Image {
            id: img
            anchors.fill: parent
            source: parent.source
            asynchronous: true
            fillMode: Image.PreserveAspectCrop
            clip: true
        }
    }

    Item {
        width: parent.width + ranking.unit * 28   // out to the edge of the card
        height: big.height
        Art { id: big; width: ranking.unit * 168; height: width; source: ranking.first.cover || ""; name: ranking.first.title || "" }
        WrappedArt { anchors { left: big.right; right: parent.right; top: parent.top; bottom: parent.bottom } fromRight: true; ink: ranking.spark; seed: ranking.seed; opacity: ranking.artStrength }
    }
    Column {
        width: parent.width
        spacing: ranking.unit * 2
        Text {
            width: parent.width
            text: ranking.first.title || ""
            color: ranking.ink
            font { family: Theme.displayFamily; pixelSize: ranking.unit * 25; weight: Ui.wide ? Font.ExtraBold : Font.Normal }
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            text: [ranking.first.author, ranking.valueOf(ranking.first)].filter(t => t).join("  ·  ")
            color: ranking.soft
            font.pixelSize: ranking.unit * 14
            elide: Text.ElideRight
        }
    }
    Repeater {
        id: others
        model: ranking.rows.slice(1, 5)
        Item {
            id: row
            required property var modelData
            required property int index
            readonly property bool loading: art.loading
            width: ranking.width
            height: ranking.unit * 38
            Text {
                id: number
                width: ranking.unit * 24
                anchors.verticalCenter: parent.verticalCenter
                text: row.index + 2
                color: ranking.ink
                font { family: Theme.displayFamily; pixelSize: ranking.unit * 20 }
            }
            Art { id: art; anchors.left: number.right; width: parent.height; height: width; source: row.modelData.cover || ""; name: row.modelData.title }
            Column {
                anchors { left: art.right; leftMargin: ranking.unit * 10; right: parent.right; verticalCenter: parent.verticalCenter }
                Text { width: parent.width; text: row.modelData.title; color: ranking.ink; font { pixelSize: ranking.unit * 15; weight: Font.DemiBold } elide: Text.ElideRight }
                Text {
                    width: parent.width
                    text: [row.modelData.author, ranking.valueOf(row.modelData)].filter(t => t).join("  ·  ")
                    color: ranking.soft
                    font.pixelSize: ranking.unit * 12
                    elide: Text.ElideRight
                }
            }
        }
    }
}
