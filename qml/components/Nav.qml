// Nav: app-wide requests that any page, key or sheet can make without knowing the shell, the
// toast line (law A4), the shared item menu (law A3) and tympanicz:// links (MAP.md §5). The shell
// in use answers the requests; Toast shows what `toast` sends, ContextMenu what `menu` sends.
// shortcut: no central history stack; each sheet and station handles its own Back (INPUT.md §3),
// which covers every level we have. Add one here if an L2 ever opens another L2.
pragma Singleton
import QtQuick

QtObject {
    signal mixerRequested()
    signal searchRequested()     // the shell opens the search station
    signal placeRequested(string place)   // home, library, music, mixes, youtube, playlists, make, downloads, stats, settings
    signal toastRequested(string text, string actionText, var action)
    signal itemRequested(string itemId)   // the shell opens the details sheet
    signal menuRequested(var item)        // {itemId, episodeId?, title, author, ebook?}
    signal songsRequested()               // Music shows Navidrome.songs (an album or an artist)
    signal artistRequested()              // Music shows Navidrome.artist
    signal mixRequested(string id)        // Music shows this mixed playlist
    signal addFilesRequested()            // Main opens the "Add files" sheet
    signal devicesRequested()             // the phone opens the remote for the other devices
    signal wrappedRequested(int year)     // Main opens the yearly wrapped; 0: the current one
    signal setupRequested()               // Main opens "Set up with a code"
    signal backRequested()                // the shell closes its top sheet or station (INPUT.md §3)

    function openMixer() { mixerRequested() }
    function search() { searchRequested() }
    function go(place) { placeRequested(place) }
    function openItem(itemId) { itemRequested(itemId) }
    function openMix(id) { go("mixes"); mixRequested(id) }
    function showArtist() { go("music"); artistRequested() }
    function menu(item) { menuRequested(item) }
    function addFiles() { addFilesRequested() }
    function devices() { devicesRequested() }
    function wrapped(year) { wrappedRequested(year || 0) }
    function setUp() { setupRequested() }
    function back() { backRequested() }
    // One line of feedback with an optional action button, e.g. toast(qsTr("Removed"), qsTr("Undo"), fn).
    function toast(text, actionText, action) { toastRequested(text, actionText || "", action || null) }

    // Opens a tympanicz:// address in its owning destination (cross-links, law N5).
    function link(address) {
        const l = App.parseLink(address)
        switch (l.kind) {
        case "place": go(l.id); break
        case "item": openItem(l.id); break
        case "author": case "series": case "narrator":
            Library.groupField = l.kind   // clears the value, so set it first
            Library.groupValue = l.id
            go("library")
            break
        case "album": Navidrome.openAlbum(l.id, ""); go("music"); songsRequested(); break
        case "artist": Navidrome.openArtist(l.id); showArtist(); break
        default: return false
        }
        return true
    }
}
