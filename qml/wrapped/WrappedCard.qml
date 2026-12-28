// WrappedCard: one card of the yearly wrapped, laid out at the size of the saved picture (1080 x 1920) and scaled
// down on screen. `kind` picks what it tells: total, books, shows, songs, artists, time, mood or summary. Colors come
// from the theme and alternate from card to card; text takes whichever theme color reads best on them.
import QtQuick
import Tympanicz

Rectangle {
    id: card
    required property string kind
    required property int index
    required property var stats
    required property int year
    readonly property real unit: 3                  // one dp of a 360 x 640 card
    readonly property bool ready: !(body.item && body.item.ready === false)   // covers are there, or never will be
    width: 360 * unit
    height: 640 * unit

    readonly property var grounds: [Theme.accentAlt, Theme.surfaceAlt, Theme.accent, Theme.surfaceAlt]
    color: Qt.alpha(grounds[index % grounds.length], 1)
    readonly property color ink: readable(color)
    readonly property color soft: Qt.tint(color, Qt.alpha(ink, 0.78))
    readonly property color spark: index % 2 ? (index % 4 === 1 ? Theme.accent : Theme.accentAlt) : ink

    readonly property real artStrength: index % 2 ? 0.9 : 0.16

    function light(c) {
        const f = v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * f(c.r) + 0.7152 * f(c.g) + 0.0722 * f(c.b)
    }
    function readable(ground) {
        const l = light(ground)
        const contrast = c => { const o = light(c); return (Math.max(l, o) + 0.05) / (Math.min(l, o) + 0.05) }
        return [Theme.text, Theme.background, Theme.accentText].map(c => Qt.alpha(c, 1)).reduce((a, b) => contrast(b) > contrast(a) ? b : a)
    }
    function number(n) { return Number(n).toLocaleString(Qt.locale(), "f", 0) }
    function time(sec) {
        return sec >= 36000 ? qsTr("%1 hours").arg(number(sec / 3600))
             : sec >= 3600 ? qsTr("%1 h %2 min").arg(Math.floor(sec / 3600)).arg(Math.floor(sec % 3600 / 60)) : qsTr("%1 min").arg(Math.round(sec / 60))
    }
    function day(d) { return new Date(d).toLocaleDateString(Qt.locale(), "d MMMM") }
    function plays(n) { return n === 1 ? qsTr("1 play") : qsTr("%1 plays").arg(number(n)) }
    readonly property var moods: ({
        early: [qsTr("Early bird"), qsTr("Most of your listening happened before eleven in the morning.")],
        day: [qsTr("Daydreamer"), qsTr("Most of your listening happened in the middle of the day.")],
        evening: [qsTr("Evening regular"), qsTr("Most of your listening happened after five in the evening.")],
        night: [qsTr("Night owl"), qsTr("Most of your listening happened between eleven at night and five in the morning.")]
    })

    // Only in the free space above the text (law V2). The rankings have theirs next to the cover.
    WrappedArt {
        visible: !(body.item && body.item.ranked)
        width: parent.width
        height: Math.min(width, frame.y + body.y - card.unit * 10)
        ink: card.spark
        seed: card.index + card.year
        opacity: card.artStrength
    }

    component Title: Text {
        width: parent.width
        color: card.ink
        font { family: Theme.displayFamily; pixelSize: card.unit * (Ui.wide ? 30 : 52); weight: Ui.wide ? Font.Black : Font.Normal; capitalization: Font.AllUppercase }
        lineHeight: 0.95
        wrapMode: Text.Wrap
    }
    component Line: Text {
        width: parent.width
        color: card.soft
        font.pixelSize: card.unit * 17
        wrapMode: Text.Wrap
    }

    Item {
        id: frame
        anchors { fill: parent; margins: card.unit * 28; topMargin: card.unit * 56; bottomMargin: card.unit * 58 }
        Loader {
            id: body
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            sourceComponent: ({ total: total, books: books, shows: shows, songs: songs, artists: artists, time: months, mood: mood, summary: summary })[card.kind]
        }
    }
    // Whose it is: the year and the app, on every picture.
    Item {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: card.unit * 28; bottomMargin: card.unit * 22 }
        height: mark.height
        Text { id: mark; text: "Tympanicz"; color: card.soft; font { family: Theme.monoFamily; pixelSize: card.unit * 12; weight: Font.Bold } }
        Text { anchors.right: parent.right; text: card.year; color: card.soft; font: mark.font }
    }

    Component {
        id: total
        Column {
            spacing: card.unit * 12
            Line { text: qsTr("In %1 you listened for").arg(card.year) }
            Title { text: card.number(card.stats.seconds / 60); font.pixelSize: card.unit * (Ui.wide ? 78 : 130); wrapMode: Text.NoWrap; fontSizeMode: Text.HorizontalFit }
            Title { text: qsTr("minutes") }
            Line { visible: card.stats.seconds >= 86400; text: qsTr("That is %1 days without a break.").arg((card.stats.seconds / 86400).toLocaleString(Qt.locale(), "f", 1)) }
            WrappedTotals {
                width: parent.width
                ink: card.ink; soft: card.soft; unit: card.unit
                rows: [[qsTr("Audiobooks"), card.stats.bookSeconds], [qsTr("Podcasts"), card.stats.podcastSeconds], [qsTr("Music"), card.stats.musicSeconds]]
                      .filter(r => r[1] >= 60).map(r => [r[0], card.time(r[1])])
            }
        }
    }
    Component {
        id: books
        Column {
            readonly property bool ranked: true
            readonly property bool ready: bookList.ready
            spacing: card.unit * 14
            Title { text: qsTr("Your books") }
            WrappedRanking { id: bookList; width: parent.width; rows: card.stats.books; ink: card.ink; soft: card.soft; unit: card.unit; spark: card.spark; artStrength: card.artStrength; seed: card.index + card.year; valueOf: r => card.time(r.seconds) }
        }
    }
    Component {
        id: shows
        Column {
            readonly property bool ranked: true
            readonly property bool ready: showList.ready
            spacing: card.unit * 14
            Title { text: qsTr("Your podcasts") }
            WrappedRanking { id: showList; width: parent.width; rows: card.stats.shows; ink: card.ink; soft: card.soft; unit: card.unit; spark: card.spark; artStrength: card.artStrength; seed: card.index + card.year; valueOf: r => card.time(r.seconds) }
        }
    }
    Component {
        id: songs
        Column {
            readonly property bool ranked: true
            readonly property bool ready: songList.ready
            spacing: card.unit * 14
            Title { text: qsTr("Your songs") }
            WrappedRanking { id: songList; width: parent.width; rows: card.stats.songs; ink: card.ink; soft: card.soft; unit: card.unit; spark: card.spark; artStrength: card.artStrength; seed: card.index + card.year; valueOf: r => card.plays(r.plays) }
        }
    }
    Component {
        id: artists
        Column {
            readonly property bool ranked: true
            readonly property bool ready: artistList.ready
            spacing: card.unit * 14
            Title { text: qsTr("Your artists") }
            WrappedRanking { id: artistList; width: parent.width; rows: card.stats.artists; ink: card.ink; soft: card.soft; unit: card.unit; spark: card.spark; artStrength: card.artStrength; seed: card.index + card.year; valueOf: r => card.plays(r.plays) }
        }
    }
    Component {
        id: months
        Column {
            spacing: card.unit * 16
            Title { text: qsTr("Your year in months") }
            WrappedBars { width: parent.width; height: card.unit * 170; values: card.stats.months; ink: card.index % 2 ? card.spark : card.ink; soft: card.soft; unit: card.unit }
            WrappedTotals {
                width: parent.width
                ink: card.ink; soft: card.soft; unit: card.unit
                rows: [[qsTr("Longest day"), card.day(card.stats.busiest.date) + "  ·  " + card.time(card.stats.busiest.seconds)],
                       [qsTr("Longest streak"), card.stats.streak === 1 ? qsTr("1 day") : qsTr("%1 days in a row").arg(card.stats.streak)],
                       [qsTr("Days with something on"), card.number(card.stats.days)]]
            }
        }
    }
    Component {
        id: mood
        Column {
            spacing: card.unit * 16
            Line { text: qsTr("Your %1 listening type").arg(card.year) }
            Title { text: card.moods[card.stats.mood][0]; font.pixelSize: card.unit * (Ui.wide ? 40 : 84) }
            Line { text: card.moods[card.stats.mood][1] }
        }
    }
    Component {
        id: summary
        Column {
            spacing: card.unit * 14
            Title { text: qsTr("My %1").arg(card.year); font.pixelSize: card.unit * (Ui.wide ? 52 : 90) }
            WrappedTotals {
                width: parent.width
                ink: card.ink; soft: card.soft; unit: card.unit
                rows: {
                    const s = card.stats, top = list => list.length ? list[0].title : ""
                    return [[qsTr("Listened"), qsTr("%1 minutes").arg(card.number(s.seconds / 60))], [qsTr("Top book"), top(s.books)], [qsTr("Books finished"), s.finished ? card.number(s.finished) : ""],
                            [qsTr("Top author"), top(s.authors)], [qsTr("Top narrator"), s.narrator], [qsTr("Top podcast"), top(s.shows)],
                            [qsTr("Top song"), top(s.songs)], [qsTr("Top artist"), top(s.artists)]].filter(r => r[1])
                }
            }
        }
    }
}
