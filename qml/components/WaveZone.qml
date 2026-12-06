// WaveZone: what fills a wave zone (docs/UI-PLAN.md §2, law V2), by the theme's decor.band:
// organic waves (WaveBackdrop) or Signal's running TickerBand. Hosts size and place it and decide
// which zone it is; `text` and `alert` only matter to the ticker.
import QtQuick
import Tympanicz

Item {
    id: zone
    property real phase: 0
    property string text: ""
    property bool alert: false
    // On at all: ticker themes always draw the band; wave themes only with effects.waves.
    readonly property bool on: Theme.band === "ticker" || (Theme.band === "waves" && Theme.waves)

    WaveBackdrop {
        anchors.fill: parent
        visible: Theme.band === "waves"
        phase: zone.phase
    }
    TickerBand {
        anchors.fill: parent
        visible: Theme.band === "ticker" && zone.visible
        text: zone.text
        alert: zone.alert
        phase: zone.phase
    }
}
