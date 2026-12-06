// Nav: app-wide requests that any page, key or sheet can make without knowing the shell, and the
// toast line (law A4). The shell in use answers the requests; Toast shows what `toast` sends.
// Step 10 of the UI plan adds page routing and deep links here.
pragma Singleton
import QtQuick

QtObject {
    signal mixerRequested()
    signal searchRequested()     // the shell opens the search station
    signal placeRequested(string place)   // home, library, music, youtube, playlists, downloads, stats, settings
    signal toastRequested(string text, string actionText, var action)

    function openMixer() { mixerRequested() }
    function search() { searchRequested() }
    function go(place) { placeRequested(place) }
    // One line of feedback with an optional action button, e.g. toast(qsTr("Removed"), qsTr("Undo"), fn).
    function toast(text, actionText, action) { toastRequested(text, actionText || "", action || null) }
}
