// ListsSheet: the phone's lists for what is playing (up next, chapters, bookmarks, lyrics, trims):
// a tall bottom sheet around NowPlayingPanel, opened from Now playing's handle row.
import QtQuick
import Tympanicz

TaskSheet {
    id: sheet
    property var player: Player
    function openOn(tab) { panel.show(tab); open() }
    NowPlayingPanel {
        id: panel
        width: parent.width
        height: sheet.parent ? sheet.parent.height * (Ui.low ? 0.8 : 0.7) : 480
        player: sheet.player
        withText: false
    }
}
