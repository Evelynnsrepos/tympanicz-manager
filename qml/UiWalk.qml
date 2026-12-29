// UiWalk: the flow walk behind `--ui-walk` (docs/UI-PLAN.md build step 11, docs/ui/FLOWS.md tests).
// Without a server it drives the shell the way a person would, through Nav: every destination and
// Music tab, search open and back, the Mixer, the item menu, the details sheet and back, links,
// a toast, every Settings section, then every sheet, menu and dialog in turn. After each step
// SpillCheck looks for anything that runs past the screen edge. With --setup-test it walks the
// setup steps instead. Each step logs "ui-walk: <step>"; a failed check logs "ui-walk FAIL"; the
// end logs "ui-walk: done" and quits. CI runs it on both shells, at phone, tablet and desktop
// sizes, and fails on QML warnings or a FAIL line.
import QtQuick
import QtQuick.Controls
import Tympanicz

Item {
    id: walk
    property var mixer
    property var menu
    property var warning
    property int step: 0
    // Long on purpose: titles and names that do not fit must elide or wrap, never spill.
    readonly property var probe: ({ itemId: "li_walk", title: "The Extraordinarily Long and Winding Chronicle of the Lighthouse Keeper's Seventh Daughter",
                                    author: "Maximiliane Josephine von Hohenzollern-Sigmaringen" })
    readonly property var win: Window.window
    readonly property bool setup: Qt.application.arguments.indexOf("--setup-test") >= 0
    property SpillCheck spills: SpillCheck {}

    function check(ok, what) { if (!ok) console.warn("ui-walk FAIL:", what) }
    function find(item, test) {
        if (!item) return null
        if (test(item)) return item
        for (let i = 0; i < item.children.length; i++) { const f = find(item.children[i], test); if (f) return f }
        return null
    }
    function settings(section) { const p = find(win.contentItem, i => i.objectName === "settingsPage"); check(!!p, "no settings page"); if (p) p.section = section }
    function setupStep(n) { const p = find(win.contentItem, i => i instanceof SetupPage); check(!!p, "no setup page"); if (p) p.step = n }
    // Every sheet, menu and dialog: open, then (next step) check and close.
    function addPopups() {
        const list = Popups.all(win).filter(p => !p.opened)
        for (const p of list) {
            const name = String(p).split("(")[0]
            // The details sheet opens on an item id; everything else opens bare.
            steps.push(["open " + name, () => name.startsWith("ItemDialog") ? p.open(probe.itemId) : p.open()])
            steps.push(["close " + name, () => p.close()])
        }
    }

    property var steps: setup ? [
        ["setup: account", () => setupStep(0)],
        ["setup: audiobookshelf", () => setupStep(1)],
        ["setup: music", () => setupStep(2)],
    ] : [
        ["home", () => Nav.go("home")],
        ["library", () => Nav.go("library")],
        ["music", () => Nav.go("music")],
        ["songs of a list", () => Nav.songsRequested()],
        ["an artist", () => { Navidrome.openArtist(probe.author); Nav.showArtist() }],
        ["music on this device", () => { const p = find(win.contentItem, i => i instanceof MusicPage); check(!!p, "no music page"); if (p) p.showGrid(2) }],
        ["mixes tab", () => Nav.go("mixes")],
        ["a mix", () => { if (Mixes.playlists.length) Nav.openMix(Mixes.playlists[0].id) }],
        ["youtube tab", () => Nav.go("youtube")],
        ["create", () => Nav.go("make")],
        ["downloads", () => Nav.go("downloads")],
        ["stats", () => Nav.go("stats")],
        ["yearly wrapped", () => Nav.wrapped()],
        ["wrapped closes", () => Popups.all(win).filter(p => p instanceof WrappedView).forEach(p => { check(p.opened, "wrapped did not open"); p.close() })],
        ["settings", () => Nav.go("settings")],
        ["set up with a code", () => Nav.setUp()],
        ["set up: the code", () => Transfer.show(true)],
        ["set up closes", () => Popups.all(win).filter(p => p instanceof SetupSheet).forEach(p => { check(p.opened, "set up did not open"); p.close() })],
        ["search (F14)", () => Nav.search()],
        ["search back", () => Nav.back()],
        ["mixer (F6)", () => Nav.openMixer()],
        ["mixer closes", () => { check(mixer.visible, "mixer did not open"); mixer.close() }],
        ["item menu (A1, A3)", () => { check(Actions.forItem(probe).length >= 3, "too few actions"); Nav.menu(probe) }],
        ["item menu closes", () => { check(menu.visible, "menu did not open"); menu.dismiss() }],
        ["details (F3)", () => Nav.openItem(probe.itemId)],
        ["details back", () => Nav.back()],
        ["podcast (F9)", () => { for (const id in Podcasts.shows) { Nav.openItem(id); break } }],
        ["podcast back", () => Nav.back()],
        ["link to author", () => check(Nav.link(App.link("author", "Tester")), "author link")],
        ["link to a place", () => { Library.groupField = ""; check(Nav.link("tympanicz://home"), "place link") }],
        ["bad link refused", () => check(!Nav.link("https://example.org"), "bad link accepted")],
        ["toast", () => Nav.toast("ui-walk")],
        ["settings: account", () => { Nav.go("settings"); settings("account") }],
        ["settings: connections", () => settings("connections")],
        ["settings: playback", () => settings("playback")],
        ["settings: read4u", () => settings("read4u")],
        ["make a preset", () => { const p = find(win.contentItem, i => i instanceof PresetEditor && i.visible); if (p) p.open = true }],
        ["settings: appearance", () => settings("appearance")],
        ["settings: about", () => settings("about")],
        ["server steps in: warning", () => MakeElsewhere.warned(MakeElsewhere.jobs.length ? MakeElsewhere.jobs[0].id : "", qsTr("%1 is off, so your server makes this audiobook.").arg("a-computer-with-a-long-name"))],
        ["server steps in: closes", () => { check(warning.opened, "warning did not open"); warning.close() }],
        ["chapters to make", () => AudiobookMaker.chaptersReady("tts_file_1")],
        ["chapters close", () => Popups.all(win).filter(p => p.opened && p.title === qsTr("Chapters")).forEach(p => p.close())],
        ["chapters another device makes", () => { Nav.go("make"); const p = find(win.contentItem, i => i instanceof SharedBookRow && i.visible); if (p) p.chaptersRequested(p.modelData.id) }],
        ["those close", () => Popups.all(win).filter(p => p.opened && p instanceof SharedChaptersSheet).forEach(p => p.close())],
        ["comic", () => { Nav.go("home"); Reader.openItem("li_comic", probe.title, "cbz") }],
        ["comic: next page", () => { if (Reader.open) Reader.goTo(1) }],
        ["comic closes", () => Ui.mobileShell ? Nav.back() : Reader.close()],
        ["comic closed", () => check(!Reader.open, "the comic did not close")],
        ["home again", () => Nav.go("home")],
        ["long lists get the page", () => { Nav.go("music"); Nav.songsRequested() }],
        ["long lists: checked", () => { const l = find(win.contentItem, i => i instanceof MusicPage).flickable
                                        check(l && l.height > win.height * 0.6, "the songs have too little room") }],
    ].concat(Ui.mobileShell ? backSteps : [], Ui.phone ? turnSteps : [], [
        ["home once more", () => Nav.go("home")],
        ["sheets, menus and dialogs", () => addPopups()],
    ])
    // Phones: Back closes what is open, then retraces the places down to the first one (BackTrail).
    readonly property var backSteps: {
        const shell = () => find(win.contentItem, i => i.objectName === "shell")
        const music = () => find(win.contentItem, i => i instanceof MusicPage)
        const at = (page, ok, what) => { check(shell().page === page && ok, "Back did not lead to " + what); Nav.back() }
        return [
            ["back: start", () => { const s = shell(); Nav.go("home"); s.trail.past = []; s.trail.last = null; music().showGrid(0) }],
            ["back: library", () => Nav.go("library")],
            ["back: albums", () => Nav.go("music")],
            ["back: an album", () => Nav.songsRequested()],
            ["back: settings", () => Nav.go("settings")],
            ["back: a section", () => settings("playback")],
            ["back: details over it", () => Nav.openItem(probe.itemId)],
            ["back: closes them", () => { check(!!Popups.top(win), "no details"); Nav.back() }],
            ["back: they are going", () => {}],
            ["back: to the section", () => { check(!Popups.top(win), "Back did not close the details: " + Popups.top(win)); at(4, shell().trail.here.view.section === "playback", "the section") }],
            ["back: to settings", () => at(4, shell().trail.here.view.section !== "playback", "the settings")],
            ["back: to the album", () => at(7, music().showingSongs, "the album")],
            ["back: to the albums", () => at(7, !music().showingSongs, "the albums")],
            ["back: to the library", () => at(1, true, "the library")],
            ["back: to the first page", () => check(shell().page === 0 && shell().trail.past.length === 0, "Back did not end on the first page")],
        ]
    }

    // Phones: turning keeps the page and what is open, and the player uses the space it gets either way.
    function turn() { const w = win.width; win.width = win.height; win.height = w }
    function player() { return Popups.all(win).find(p => p instanceof NowPlayingSheet) }
    function checkPlayer() {
        const art = find(player().contentItem, i => i instanceof RingCover)
        check(player().opened, "the player closed when turned")
        if (art && art.visible)
            check(art.width >= (win.width > win.height ? win.height * 0.6 : Math.min(win.width * 0.75, win.height * 0.24)), "the cover is only " + Math.round(art.width) + " wide")
    }
    readonly property var turnSteps: [
        ["turn: a settings section", () => { Nav.go("settings"); settings("playback") }],
        ["turn: the phone", () => turn()],
        ["turn: still there", () => check(find(win.contentItem, i => i.objectName === "settingsPage").section === "playback", "turning lost the section")],
        ["turn: the player", () => { ReadAlong.shown = false; player().open() }],
        ["turn: the player, back", () => { checkPlayer(); turn() }],
        ["turn: the player, turned", () => {}],
        ["turn: the player closes", () => { checkPlayer(); player().close() }],
    ]

    Timer {
        interval: 500
        repeat: true
        running: true
        onTriggered: {
            if (walk.step > 0 && walk.spills.scan(walk.win, walk.steps[walk.step - 1][0]))
                return
            if (walk.step >= walk.steps.length) {
                console.info("ui-walk: done")
                stop()
                Qt.quit()
                return
            }
            const s = walk.steps[walk.step++]
            console.info("ui-walk:", s[0])
            s[1]()
        }
    }
}
