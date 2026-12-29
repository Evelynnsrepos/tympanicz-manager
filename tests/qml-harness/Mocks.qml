// Mocks: stand-ins for the C++ context objects, with a sample library (some titles and names
// deliberately long, to catch spills), for the QML harness (run.py).
import QtQuick

QtObject {
    id: m
    property var covers: ({})
    // As long as real ones are: an error must wrap or elide, never widen its page.
    readonly property string longError: "Could not do that: Error transferring http://abs.home.lan/api/items/li_walk/ebook/ino - server replied: Bad Gateway"
    function item(id, title, author, prog) {
        return { id: id, itemId: id, title: title, mediaType: "book", media: { metadata: { title: title, authorName: author } },
                 userMediaProgress: prog > 0 ? { progress: prog } : null, reason: "Because you listened to " + author, author: author }
    }
    property var books: [
        item("b1", "The Extraordinarily Long and Winding Chronicle of the Lighthouse Keeper's Seventh Daughter", "Maximiliane Josephine von Hohenzollern-Sigmaringen", .62), item("b2", "A Field Guide to Fog", "Tobin Rask", .38),
        item("b3", "Neon Monastery", "Kei Arada", .12), item("b4", "The Hollow Crown of Ash", "Ren Calloway", .81),
        item("b5", "Salt and Starlight", "Mara Velde", 0), item("b6", "Harbor of Glass", "Mara Velde", 0),
        item("b7", "Ghosts of the Copper Coast", "Kei Arada", 0), item("b8", "Embers Remember", "Ren Calloway", 0),
        item("b9", "Signal in the Static", "Kei Arada", 0), item("b10", "The Long Way Down River", "Jonah Ferris", 0),
        item("b11", "Midnight at the Observatory", "Odile Brenner", 0), item("b12", "Paper Lanterns", "Yuki Sato-Brandt", 0)]

    property QtObject sleepObj: QtObject { property bool active: false; property bool endOfChapter: false; property int remaining: 0
        function start(m) {} function stop() {} function startEndOfChapter() {} }
    property QtObject speech: QtObject {
        property bool loaded: true; property bool playing: true; property bool buffering: false; property bool waiting: false
        property string itemId: "b2"; property string title: "Supercalifragilisticexpialidociously_Unbreakable_Title_Without_Spaces_Volume_Two"; property string author: "Maximiliane Josephine von Hohenzollern-Sigmaringen und Weitere"
        property string cover: ""; property real duration: 14 * 1950; property real position: 1950 + 754
        property string chapterTitle: "Chapter Forty-Two: In Which Absolutely Everything Happens At Once"; property int chapterIndex: 1
        property real chapterStart: 1950; property real chapterEnd: 3900; property real rate: 1.0; property real volume: 0.82; property real volumeLevel: 0.94
        property var chapters: ["The Shoreline", "A Field Guide", "Low Visibility", "Horn at Night", "The Lighthouse Keeper",
            "Salt in the Air", "Parting", "The Grey Weeks", "Landfall", "Afterwards", "Fog Lifts", "Harbor", "Home", "Notes"]
            .map((t, i) => ({ title: t, start: i * 1950, end: (i + 1) * 1950 }))
        property var trims: []; property bool cleanup: false; property int skipBackSeconds: 30; property int skipForwardSeconds: 30
        property QtObject sleep: m.sleepObj
        property int songCrossfade: 0; property bool gapless: true; property bool evenLoudness: true
        signal itemChanged()
        function toggle() { playing = !playing } function play() { playing = true } function pause() { playing = false }
        function seek(p) { position = p } function skipBack() {} function skipForward() {} function nextChapter() {}
        function previousChapter() {} function seekChapter(i) {} function unload() {}
    }
    property QtObject music: QtObject { property bool loaded: false; property bool playing: false; property int songCrossfade: 0; property bool gapless: true; property bool evenLoudness: true
        property string title: ""; property real position: 0; property real duration: 1; property real volume: 1; property real volumeLevel: 1
        property var chapters: []; property var trims: []; property QtObject sleep: m.sleepObj; property real rate: 1
        function pause() {} function toggle() {} }

    property QtObject m_App: QtObject { property bool addingAccount: false; property bool loginsWontLast: false; property bool setupDone: true; property bool taskbarRight: false
        signal itemReplaced(var previous); signal playFailed(string title, bool skipped)
        function formatTime(s) { s = Math.max(0, Math.floor(s)); const h = Math.floor(s / 3600), mm = Math.floor(s % 3600 / 60), ss = s % 60
            return (h ? h + ":" + String(mm).padStart(2, "0") : mm) + ":" + String(ss).padStart(2, "0") }
        function playItem() {} function playFrom() {} function addToQueue() {} function playNext() {} function playList() {} function link() { return "" }
        function parseLink() { return ({}) } function nextInQueue() {} function previousInQueue() {} function playQueuePosition() {}
        signal finishedSet(); function setFinished() {} function isFinished() { return false }
        function moveTaskToBack() {} function deleteAllData() {} function downloadSongs() {}
        property bool syncVolume: true }
    property QtObject m_Abs: QtObject { property var accounts: []; property bool busy: false; property string error: ""
        property var libraries: [{ id: "l1", name: "Audiobooks", mediaType: "book" }, { id: "l2", name: "Music", mediaType: "music" }, { id: "l3", name: "Podcasts", mediaType: "podcast" }]
        property bool loggedIn: true; property bool online: true; property var playlists: [{ id: "pl1", name: "An Extremely Long Playlist Name That Keeps Going And Going", items: m.books }, { id: "pl2", name: "Night drive", items: m.books }]; property string serverUrl: "http://abs.home.lan"
        property var stats: ({ totalTime: 2231400, today: 38580, streakDays: 128,   // long times, as after a year of listening
            week: ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"].map((d, i) => ({ label: d, seconds: 9000 + i * 4930 })),
            top: m.books.slice(0, 10).map((b, i) => ({ itemId: b.id, title: b.title, author: b.author, seconds: 431000 - i * 38000 })) }); property string username: "Bartholomew-Alexander.Featherstonehaugh"
        signal shelvesLoaded(string libraryId, var list); signal progressChanged(); signal bookmarksChanged()
        signal collectionsLoaded(var list); signal itemLoaded(var item); signal sessionChanged()
        function coverUrl(id) { return "" } function fetchShelves(id) { Qt.callLater(() => shelvesLoaded(id, [
            { id: "continue", label: "Continue listening", type: "book", entities: m.books.slice(0, 4) },
            { id: "recent", label: "Recently added", type: "book", entities: m.books.slice(6) }])) }
        function bookmarksFor() { return [] } function playlistEntries() { return m.books }
        function fetchItem(id) { if (/^(b|li_walk)/.test(id)) Qt.callLater(() => itemLoaded({ id: id, libraryId: "l1", mediaType: "book", media: { metadata: { title: m.books[1].title, authorName: m.books[1].author, description: "All about fog. ".repeat(40) },
                duration: 27300, tracks: [1], chapters: m.speech.chapters } }))
            if (id === "p1") Qt.callLater(() => itemLoaded({ id: "p1", libraryId: "l3", mediaType: "podcast", media: { metadata: { title: m.m_Podcasts.show, author: "Maximiliane Josephine von Hohenzollern-Sigmaringen", description: "All about lighthouses.", feedUrl: "f1" },
            episodes: m.m_Podcasts.recent.map(e => ({ id: e.episodeId, title: e.title })) } })) }
        function fetchStats() {} function fetchPlaylists() {} function fetchCollections() {} function login() {}
        function logout() {} function addBookmark() {} function removeBookmark() {} function addToPlaylist() {} function createPlaylist() {}
        function deletePlaylist() {} function removeFromPlaylist() {} function switchAccount() {} }
    property QtObject m_Profile: QtObject { property string id: "p1"; property string name: "Evelynn"; property string status: ""; function exportData() {} }
    property QtObject m_Logins: QtObject { property var saved: ["Audiobookshelf", "Music server"]; property string note: "" }
    property QtObject m_AccountSync: QtObject { property bool busy: false; property bool vaultOpen: false; function openVault() {} property string lastSync: ""; property bool linked: false
        property string server: ""; property string status: ""; property string username: ""
        function deleteServerAccount() {} function exportServerData() {} function linkProfile() {} function signIn() {} function syncNow() {} function unlink() {} }
    property QtObject m_Library: ListModel {
        property int count: 12; property bool downloadedOnly: false; property string filter: ""; property string groupField: ""
        property string groupValue: ""; property string libraryId: "l1"; property string sortBy: "title"
        function reload() {} function entries() { return m.books } function groups() { return [] } function search() { return m.books }
        function suggestions(n) { return m.books.slice(4, 4 + n) }
        Component.onCompleted: m.books.forEach(b => append({ itemId: b.id, title: b.title, author: b.author, progress: b.userMediaProgress ? b.userMediaProgress.progress : 0,
            cover: "", mediaType: "book", downloaded: false, duration: 36000, series: "", narrator: "" }))
    }
    property QtObject m_Mixer: QtObject { property bool anyPlaying: true; property bool both: false; property bool duck: true; property real duckLevel: 0.3
        property bool ducking: false; property string focus: "speech"; property string mode: "one"; property QtObject music: m.music
        property QtObject side: m.music; property QtObject speech: m.speech
        signal crossStart(string started, string other, bool otherPaused, real otherPosition)
        function playAll() {} function swapFocus() {} function toggleAll() {} function unloadAll() {} function holding() { return null } }
    property QtObject m_Downloads: QtObject { property real activeProgress: 0; property bool autoDeleteFinished: false; property real bytesUsed: 4.2e9
        property var downloads: [{ itemId: "tts_file_1", episodeId: "", title: "The Extraordinarily Long and Winding Chronicle of the Lighthouse Keeper's Seventh Daughter", author: "", size: 3.1e8, duration: 41000, cover: "", chapterCount: 48, nextChapter: 7, skipped: [3, 4], wanted: [7, 8], tracks: [1] },
            { itemId: "tts_file_2", episodeId: "", title: "Short Tales", author: "E. Hale", size: 3.1e7, duration: 4100, cover: "", chapterCount: 9, nextChapter: 9, tracks: [1] },
            { itemId: "b2", episodeId: "", title: "A Field Guide to Fog", author: "Tobin Rask", size: 3.1e7, duration: 41000, cover: "", parts: [[3600, 14400], [36000, 39600]], ebook: "epub", tracks: [1] }]
        property string error: ""; property int storageLimitMb: 0; property int keepAheadMinutes: 180; property bool waiting: true; property int count: 2
        property var queue: [1, 2, 3, 4, 5, 6].map(i => ({ itemId: "nd:q" + i, episodeId: "", title: "An Unreasonably Long Song Title (Extended Club Remix Featuring Everyone) " + i, active: i === 1, part: false }))
        function parts() { return [{ from: 3600, to: 14400 }, { from: 36000, to: 39600 }] } function downloadPart() {} function downloadEpisodes() {} function cancelAll() {}

        function cancel() {} function download() {} function isDownloaded() { return false } function isQueued() { return false } function remove() {}
        function offlineItem() { return ({}) } function coverOf() { return "" }
        function serverId(id) { return id === "tts_file_1" ? "li_1" : "" } }
    property QtObject m_Sync: QtObject { property int pendingCount: 0; function resumeTime() { return 4321 }
        function place(id, ep) { return ep === "e2" ? { isFinished: true, currentTime: 100 } : ep === "e3" ? { currentTime: 754 } : ({}) } }
    property QtObject m_Tray: QtObject { property bool available: false; property bool closeToTray: false }
    property QtObject m_ShellColors: QtObject { property bool available: true; property bool enabled: true; property string file: "/home/someone-with-a-long-name/.config/tympanicz/colors.json"; property string defaultFile: file; property string pywalFile: "/home/someone-with-a-long-name/.cache/wal/colors.json"; property string status: "Following /home/someone-with-a-long-name/.config/tympanicz/colors.json" }
    property QtObject m_ThemeInstaller: QtObject { property bool busy: false
        property string status: "Installed \"Midnight Over The Extraordinarily Long H\". Your shell's colors are on top of it."
        function install() {} function update() {} function remove() {} }
    property QtObject m_Lyrics: QtObject { property var lines: []; property string status: ""; property bool synced: false; function fetch() {} function lineAt() { return -1 } }
    property QtObject m_ReadAlong: QtObject { property bool available: true; property bool loading: false; property bool estimated: true; property bool shown: true; property int current: 3
        property var lines: ["Chapter Three", "The lighthouse stood at the end of the land.", "Nobody had climbed it in years.", "She put her hand on the cold door, and for a moment she thought of the letters, all of them unopened, that lay in the drawer at home.", "Then she pushed.", "It gave way without a sound.", "Inside it smelled of salt and lamp oil, although no lamp had burned there since her mother was young.", "\"Hello?\"", "Only the sea answered.", "She counted the steps as she went up, the way she had when she was small.", "Donaudampfschifffahrtselektrizitätenhauptbetriebswerkbauunterbeamtengesellschaft."]
        function seek(i) { current = i } }
    property QtObject m_Reader: QtObject { property bool busy: false; property int chapter: 0; property var chapters: ["The Shoreline, In Which Absolutely Everything Happens"]; property var pages: []; property string error: m.longError
        property string html: ""; property bool open: false; property real startFraction: 0; property string title: m.books[0].title
        function close() { open = false; pages = [] } function goTo(n) { chapter = n; chapterChanged() } function savePosition() {}
        function openItem(id, name) {   // opens as a comic: tall, wide and very long pages
            title = name; pages = [[600, 900], [1200, 900], [400, 1200], [600, 900]].map((s, i) => "data:image/svg+xml;base64," + Qt.btoa('<svg xmlns="http://www.w3.org/2000/svg" width="' + s[0] + '" height="' + s[1] + '"><rect width="100%" height="100%" fill="#eee"/><rect x="5%" y="4%" width="90%" height="44%" fill="#c55"/><rect x="5%" y="52%" width="90%" height="44%" fill="#58c"/></svg>'))
            chapter = 0; open = true } }
    property QtObject m_YouTube: QtObject { property bool busy: false; property string error: m.longError; property string instance: "https://yt.home.lan"; property var results: m.m_Navidrome.songs; function search() {} }
    property QtObject m_Navidrome: QtObject { property bool busy: false; property var playlists: []
        property var albums: [{ id: "1", title: "An Album With An Extraordinarily Long Name", author: "Some Artist With A Long Name", songCount: 30, cover: "" }]   // one album, many songs
        property string error: "Music server: Error transferring http://music.home.lan/rest/getAlbumList2 - server replied: Bad Gateway"
        property string serverUrl: ""; property bool signedIn: true; property string songsTitle: "Results for \"an unreasonably long search\""; property string songsKind: "album"; property string songsId: "1"; property int likedCount: 1; property bool transcode: false; property string username: ""
        function loadAlbums() {} function loadPlaylists() {} function openAlbum() {} function openPlaylist() {} function search() {} function signIn() {} function signOut() {} function openLiked() {} function setLiked() {}
        function isLiked(id) { return id === "nd:1" }
        function openArtist() {} function openArtistOf() {}
        property var artist: ({ id: "1", name: "Maximiliane Josephine von Hohenzollern-Sigmaringen & The Orchestra", cover: "", loading: false, songs: songs, topSongs: songs,
            about: "A very long life story that goes on and on. ".repeat(12),
            albums: [1, 2, 3, 4].map(i => ({ id: "" + i, title: "An Album With An Extraordinarily Long Name Vol. " + i, author: "", year: 2000 + i, songCount: 9, cover: "" })),
            similar: [1, 2].map(i => ({ id: "s" + i, title: "Another Artist With An Extraordinarily Long Name " + i, cover: "" })) })
        property var songs: Array.from({ length: 30 }, (_, i) => i + 1).map(i => ({ itemId: "nd:" + i, episodeId: "", title: "An Unreasonably Long Song Title (Extended Club Remix Featuring Everyone)", author: "Some Artist With A Long Name, Another One", cover: "", duration: 305 })) }
    property QtObject m_Autoplay: QtObject { property bool on: true }
    property QtObject m_Media: QtObject { property int bufferMinutes: 15 }
    property QtObject m_Offline: QtObject { property int songCount: 412
        property var lists: [{ kind: "playlist", id: "1", title: "An Extremely Long Playlist Name That Keeps Going And Going", count: 412, saved: 87, cover: "" }, { kind: "liked", id: "", title: "Liked songs", count: 3, saved: 3, cover: "" }]
        function keeps() { return false } function keep() {} function drop() {} function refresh() {} function songs() { return m.m_Navidrome.songs } }
    property QtObject m_Handoff: QtObject { function take() {} function dismiss() {}
        property var offers: [{ channel: "speech", itemId: "b1", episodeId: "", title: m.books[0].title, author: "", cover: "", position: 4321, at: 1, device: "evelynns-extraordinarily-long-laptop-name" }, { channel: "music", itemId: "nd:1", episodeId: "", title: "Low Visibility", author: "", cover: "", position: 40, at: 1, device: "" }] }
    property QtObject m_OtherDevices: QtObject { property bool watching: false; property bool allowed: true; property bool connected: true; property bool outdated: false
        signal said(string text)
        function select() {} function send() {} function jump() {} function playHere() {} function playThere() {} function playItem() {}
        property var devices: [{ id: "pc", name: current.name, playing: true, title: current.title }, { id: "tab", name: "tablet", playing: false, title: "" }]
        property var current: ({ id: "pc", name: "evelynns-extraordinarily-long-desktop-name", loaded: true, playing: true, focusedPlaying: true, buffering: false, music: true, itemId: "nd:1", episodeId: "",
            title: "An Unreasonably Long Song Title (Extended Club Remix Featuring Everyone)", author: "Some Artist With A Long Name, Another One", chapter: "", cover: "", duration: 305, rate: 1,
            volume: 0.35, back: 10, forward: 30, chaptered: false, other: "Fog", movable: true })
        property real position: 97; property int queueIndex: 1
        property var queue: [1, 2, 3, 4, 5, 6].map(i => ({ itemId: "nd:" + i, episodeId: "", title: "An Unreasonably Long Song Title (Extended Club Remix Featuring Everyone) " + i, author: "Some Artist With A Long Name" })) }
    property QtObject m_Fetch: QtObject { property bool configured: true; property bool active: false; property string error: m.longError; property var jobItems: []; property var jobs: Array.from({ length: 12 }, (_, i) => ({ id: i + 1, label: "An Extremely Long Playlist Name That Keeps Going And Going " + i, total: 40, done: 3 * i, open: 1, failed: 2, review: 1, note: "" }))
        property string message: ""; property int openJobId: 0; property var presets: []; property var review: []; property string serverUrl: ""; property bool weekly: true
        property var subscriptions: [{ id: 1, url: "https://listenbrainz.org/user/eve", playlist: "Weekly new music", note: "Weekly Exploration for eve, week of 2026-12-21 Mon", interval_hours: 24 }]
        function followWeekly() {}
        function add() {} function cancel() {} function choose() {} function configure() {} function importListFile() {} function importSpotifyFile() {}
        function retry() {} function skip() {} function subscribe() {} function unsubscribe() {} }
    property QtObject m_ReadAloud: QtObject { property bool available: true; property bool paused: false; property string sentence: ""; property bool speaking: false
        property real speed: 1; property string voice: ""; property var voices: []; function pause() {} function resume() {} function start() {} function stop() {} }
    property QtObject m_AudiobookMaker: QtObject { property bool busy: false; property string engine: "read4u"; property string piperModel: ""; property string piperPath: ""
        property real progress: 0.4; property real chapterProgress: 0.62; property string status: "Audiobook failed: Piper stopped: the Flatpak may not start programs on your computer. Allow it once in a terminal, then restart Tympanicz: flatpak override --user --talk-name=org.freedesktop.Flatpak io.github.evelynnsrepos.tympanicz"; property bool systemVoiceCanSave: false; function cancel() {} function make() {} function makeFromItem() {} function makeFromFile() {}
        property string current: ""; property int making: -1; property bool keeps: true; property var problems: ({ "tts_file_1": "Read4U stopped: torch.OutOfMemoryError: the graphics card has no memory left for this voice" }); property bool waits: true; property string bookVoice: ""; function dropRemake() {} property var queue: ({}); signal said(string text); signal chaptersReady(string itemId)
        function chapters() { return Array.from({ length: 48 }, (_, i) => ({ title: i % 3 ? "The Keeper's Seventh Daughter Climbs the Unreasonably Tall Lighthouse Once More" : "Fog", state: ["made", "made", "made", "", "", "made", "made", "making", "waiting"][i] || "", seconds: 1100 + i * 37 })) }
        function makeChapter() {} function makeFrom() {} function dontMake() {} function pause() {} function goOn() {} function usesRead4U() { return true } function setVoice() {}
        function makeMore() {} function setCover() { return true } function pasteCover() { return true } }
    property QtObject m_MakeForOthers: QtObject { property bool enabled: true }
    property QtObject m_MakeElsewhere: QtObject { property bool available: true; property bool serverStepsIn: true; property string target: "pc1"
        property var makers: [{ id: "pc1", name: "evelynns-extraordinarily-long-desktop-name", online: false }]
        property var jobs: [
            { id: "j1", title: "The Extraordinarily Long and Winding Chronicle of the Lighthouse Keeper's Seventh Daughter", text: "Your server makes chapter 2 of 48.", warning: "evelynns-extraordinarily-long-desktop-name is off, so your server makes this audiobook.", state: "making", progress: 0.1, book: "", canStop: true, canUseServer: false, canWait: true, canMakeAll: false, paused: false, voice: "quick", voices: ["quick", "my-own-cloned-voice-with-quite-a-long-name"] },
            { id: "j2", title: "Short Tales", text: "3 of 9 chapters are ready. The next ones follow while you listen.", warning: "", state: "ready", progress: 0.3, book: "b2", canStop: true, canUseServer: true, canWait: false, canMakeAll: true, paused: true, voice: "", voices: [] }]
        signal said(string text); signal warned(string job, string text);
        function request() {} function requestFile() {} function stop() {} function useServer() {} function waitForComputer() {} function makeAll() {} function pause() {} function resume() {} function setJobVoice() {} function changePreset() {}
        property var bookVoices: m.m_Read4U.bookVoices
        property var voices: ["quick", "my-own-cloned-voice-with-quite-a-long-name"]; property string voice: "" }
    property QtObject m_SharedBooks: QtObject { signal said(string text); function ask() {} function makeFound() {}
        function book(id) { return /^(b|li_walk)/.test(id) || id === "tts_s1" ? books[0] : ({}) }
        property var books: [{ key: "pc1.a", id: "tts_s1", serverId: "b2", title: "The Extraordinarily Long and Winding Chronicle of the Lighthouse Keeper's Seventh Daughter", author: "", from: "evelynns-extraordinarily-long-desktop-name",
                online: true, takes: true, here: false, working: true, stopped: false, problem: "", progress: 0.4, files: 14, made: 14, count: 48,
                chapters: Array.from({ length: 48 }, (_, i) => ({ title: i % 3 ? "The Keeper's Seventh Daughter Climbs the Unreasonably Tall Lighthouse Once More" : "Fog", state: i < 14 ? "made" : ["making", "waiting", "asked"][i - 14] || "", seconds: 1100 + i * 37 })) },
            { key: "pc1.b", id: "tts_s2", serverId: "", title: "Fog", author: "", from: "evelynns-extraordinarily-long-desktop-name", online: false, takes: true, here: false, working: false, stopped: true, problem: "", progress: 0, files: 0, made: 0, count: 3, chapters: [] }]
        property var found: [{ device: "pc1", id: "f1", title: "An Unreasonably Long Book File Name That Nobody Ever Shortened Because Why Would They", format: "pdf", from: "evelynns-extraordinarily-long-desktop-name", online: true, takes: true, asked: false }] }
    property QtObject m_BookFolder: QtObject { property string folder: "/home/evelyn/Documents/Books and other extraordinarily long folder names/To listen"
        property var books: [{ file: "file:///a.epub", title: "The Extraordinarily Long and Winding Chronicle of the Lighthouse Keeper's Seventh Daughter", format: "epub" }, { file: "file:///b.pdf", title: "Fog", format: "pdf" }]
        function choose() {} function look() {} }
    property QtObject m_Shelf: QtObject { property bool enabled: true; property string library: "l1"
        property var libraries: [{ id: "l1", name: "Audiobooks And Other Long Things" }, { id: "l2", name: "Kids" }]
        property string status: "Your Audiobookshelf account may not upload, so these books stay on this device. The server's admin can allow it under Users." }
    property QtObject m_AddFiles: ListModel { property bool reading: false; property var kinds: ["audiobook", "ebook", "music"]; property bool sending: false; property bool canStart: true
        property string status: ""; property bool booksReady: false; property bool musicReady: false; property string audiobookLibrary: "l1"; property string ebookLibrary: "l2"
        property var libraries: [{ id: "l1", name: "Audiobooks And Other Long Things" }, { id: "l2", name: "Ebooks" }]
        signal finished(int added, int failed)
        function drop(u, k) { console.log("DROP", u, JSON.stringify(k)) } function setLibrary() {} function setKind(i, k) { setProperty(i, "kind", k) } function setTitle() {} function setAuthor() {} function remove(i) {} function start() {} function closed() {}
        Component.onCompleted: {
            append({ kind: "audiobook", title: m.books[0].title, author: m.books[0].author, files: 48, extras: 2, size: 1.3e9, sendState: "sending", progress: 0.4, error: "" })
            append({ kind: "audiobook", title: m.books[0].title, author: m.books[0].author, files: 1, extras: 0, size: 4.1e8, sendState: "failed", progress: 0, error: "Your library already has a book with this title and author. Change the title to add this one too." })
            append({ kind: "ebook", title: "A Field Guide to Fog", author: "", files: 1, extras: 0, size: 4.1e6, sendState: "", progress: 0, error: "" })
            append({ kind: "music", title: "An Unreasonably Long Album Title (Extended Anniversary Edition)", author: "Some Artist With A Long Name", files: 14, extras: 1, size: 9.1e7, sendState: "", progress: 0, error: "" }) } }
    property QtObject m_Read4U: QtObject { property string path: "/home/someone-with-a-long-name/.local/share/read4u/bin/r4u"; property bool own: true; property bool ready: true; property bool busy: false
        property string status: "Read4U could not start: the Flatpak may not start programs on your computer. Allow it once in a terminal, then restart Tympanicz: flatpak override --user --talk-name=org.freedesktop.Flatpak io.github.evelynnsrepos.tympanicz"; property string voice: voices[0]; property string device: "gpu"
        property var voices: ["my-own-cloned-voice-with-quite-a-long-name", "kokoro", "kokoro:af_heart"]
        property int gpuLimit: 70; property bool booksPaused: true; property string germanVoice: "voxcpm:a calm, warm woman"; property var germanVoices: [germanVoice, "pocket:juergen"]
        property var bookVoices: ({ voices: choices, presets: [{ name: "fast", quality: "fast", en: "kokoro", de: "pocket:juergen", own: false }, { name: "a preset with quite a long name as well", quality: "best", en: "kokoro", de: "", own: true }], en: voices, de: germanVoices })
        function describe(v) { return v.replace("preset:", "") } function setGpuLimit() {} function savePreset() { return true } function removePreset() { return true } function resumeBooks() {}
        property var choices: ["preset:fast", "preset:a preset with quite a long name as well", "quick", "my-own-cloned-voice-with-quite-a-long-name"]
        function refresh() {} function setVoice() {} function setDevice() {} function openSetup() {} }
    property QtObject m_Actions: QtObject { function forItem() { return [{ key: "play", label: "Play", icon: "play" }, { key: "next", label: "Play next", icon: "list-start" }, { key: "queue", label: "Add to queue", icon: "list-plus" }] } function run() {} }
    property QtObject m_Wrapped: QtObject { property int year: 2026; property var years: [2026, 2025]; property bool loading: false; property bool incomplete: false; property int fresh: 2026
        function rows(list, by) { return list.map((b, i) => ({ itemId: b.itemId, title: b.title, author: b.author, cover: "", seconds: by * (9 - i) + 740, plays: 240 - i * 31 })) }
        property var stats: ({ seconds: 2231400, bookSeconds: 1402000, podcastSeconds: 212400, musicSeconds: 617000, books: rows(m.books.slice(0, 5), 21000), shows: rows(m.books.slice(1, 4), 7000),
            songs: rows(m.books.slice(1, 9), 2000), artists: rows(m.books.slice(0, 5), 2500), authors: [{ title: "Maximiliane Josephine von Hohenzollern-Sigmaringen", seconds: 9000 }], narrator: "Bartholomew-Alexander Featherstonehaugh",
            bookCount: 31, finished: 24, songCount: 812, plays: 9124, days: 301, busiest: { date: new Date(2026, 9, 12), seconds: 41000 }, streak: 64,
            months: [120, 180, 90, 210, 260, 170, 140, 300, 280, 410, 330, 190], hours: [], mood: "evening", undated: 5000 })
        function open(y) { fresh = 0; if (y) year = y } function save() { return true } function saveInto() { return true } function copy() {} function addToShare() {} function share() {} }
    property QtObject m_Transfer: QtObject { property string state: "idle"; property bool gives: true; property bool canScan: true; property string number: "4821"
        property string code: "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='45' height='45'><rect width='45' height='45' fill='white'/><rect x='4' y='4' width='37' height='37'/></svg>"
        property string otherName: "evelynns-extraordinarily-long-desktop-name"; property string problem: "Can't reach the other device. Both have to be in the same home network (or both in Tailscale), and the code has to be open there."
        property var got: ["Audiobookshelf", "Music server", "Get music", "Sync server", "Settings and themes"]
        property var todo: ["Sync server: sign in once under Settings > Account & data. The server couldn't be reached, or needs an update to give out logins."]
        function show(g) { gives = g; state = "code" } function openCamera() { state = "searching" } function watch() {} function confirm() { state = "waiting" } function stop() { state = "idle" } }
    property QtObject m_Podcasts: QtObject { property bool canManage: true; property bool searching: false; property string error: m.longError; property string subscribing: ""
        property string show: "The Extraordinarily Long Podcast About Lighthouses, Fog and Everything In Between"
        property var shows: ({ p1: { title: show, feedUrl: "f1", libraryId: "l3", subscribed: true } }); property var freshShows: ["b2"]; property var fetching: ["u2"]
        property var recent: [1, 2, 3].map(i => ({ itemId: "p1", episodeId: "e" + i, title: "Episode " + i + ": In Which Absolutely Everything Happens At Once", author: show, duration: 3605, published: 1.79e12 }))
        property var results: [{ title: show, author: "Maximiliane Josephine von Hohenzollern-Sigmaringen", count: 1204, feedUrl: "f1" }, { title: "Fogcast", author: "Tobin Rask", count: 12, feedUrl: "f2" }]
        signal said(string text); signal episodesChanged(string itemId); signal feedLoaded(string itemId, var episodes, string error)
        function episodes(item, filter) { return item.media.episodes.map(e => ({ id: e.id, title: e.title, published: 1.79e12, duration: 3605, description: "<p>Notes with a <a href='https://example.org'>link</a>.</p>" })) }
        function loadFeed(item) { feedLoaded(item.id, [1, 2].map(i => ({ url: "u" + i, title: "Old Episode " + i + ": Low Visibility On An Unreasonably Long Winter Evening", published: 1.6e12, duration: 0, description: "" })), "") }
        function showWith(feed) { return feed === "f1" ? "p1" : "" } function keepsNew() { return true } function setKeepsNew() {}
        function search() {} function subscribe() {} function setSubscribed() {} function fetchEpisode() {} function refresh() {} }
    property QtObject m_Mixes: QtObject { signal saveFailed(string name)
        property var playlists: [{ id: "m1", name: "An Extremely Long Playlist Name That Keeps Going And Going", count: 3, wanted: 1, cover: "" }, { id: "m2", name: "Night drive", count: 412, wanted: 0, cover: "" }]
        function songs() { return [{ itemId: "nd:1", title: "An Unreasonably Long Song Title (Extended Club Remix Featuring Everyone)", author: "Some Artist With A Long Name, Another One", cover: "", duration: 305, wanted: false },
            { itemId: "yt:2", title: "Low Visibility", author: "Kei Arada", cover: "", duration: 215, wanted: false },
            { itemId: "want:3", title: "Horn at Night", author: "Tobin Rask", cover: "", duration: 0, wanted: true }] }
        function create() { return "m1" } function rename() {} function remove() { return ({}) } function restore() {} function add() { return true } function removeAt() {} function move() {} }
    property QtObject m_MixImport: QtObject { property string error: m.longError; property bool busy: false; property string status: "Found 1380 of 1402 songs. Your Invidious instance stopped answering, so try the rest again later."
        property var playlists: [{ name: "Liked songs", count: 1402, added: true }, { name: "An Extremely Long Playlist Name That Keeps Going And Going", count: 87, added: false }]
        function open() {} function add() {} function addAll() {} function find() {} function stop() {} }
    property QtObject m_Queue: QtObject { property string repeat: "off"; property bool shuffle: false; function cycleRepeat() {} }
}
