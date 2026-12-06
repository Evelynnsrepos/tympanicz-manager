// UiWalk: the flow walk behind `--ui-walk` (docs/UI-PLAN.md build step 11, docs/ui/FLOWS.md tests).
// Without a server it drives the shell the way a person would, through Nav: every destination and
// Music tab, search open and back, the Mixer, the item menu, the details sheet and back, links,
// a toast. Each step logs "ui-walk: <step>"; a failed check logs "ui-walk FAIL"; the end logs
// "ui-walk: done" and quits. CI runs it on both shells and fails on QML warnings or a FAIL line.
import QtQuick
import Tympanicz

Item {
    id: walk
    property var mixer
    property var menu
    property int step: 0
    readonly property var probe: ({ itemId: "li_walk", title: "Walk", author: "Tester" })

    function check(ok, what) { if (!ok) console.warn("ui-walk FAIL:", what) }

    readonly property var steps: [
        ["home", () => Nav.go("home")],
        ["library", () => Nav.go("library")],
        ["music", () => Nav.go("music")],
        ["youtube tab", () => Nav.go("youtube")],
        ["downloads", () => Nav.go("downloads")],
        ["stats", () => Nav.go("stats")],
        ["settings", () => Nav.go("settings")],
        ["search (F14)", () => Nav.search()],
        ["search back", () => Nav.back()],
        ["mixer (F6)", () => Nav.openMixer()],
        ["mixer closes", () => { check(mixer.visible, "mixer did not open"); mixer.close() }],
        ["item menu (A1, A3)", () => { check(Actions.forItem(probe).length >= 3, "too few actions"); Nav.menu(probe) }],
        ["item menu closes", () => { check(menu.visible, "menu did not open"); menu.dismiss() }],
        ["details (F3)", () => Nav.openItem(probe.itemId)],
        ["details back", () => Nav.back()],
        ["link to author", () => check(Nav.link(App.link("author", "Tester")), "author link")],
        ["link to a place", () => { Library.groupField = ""; check(Nav.link("tympanicz://home"), "place link") }],
        ["bad link refused", () => check(!Nav.link("https://example.org"), "bad link accepted")],
        ["toast", () => Nav.toast("ui-walk")],
    ]

    Timer {
        interval: 500
        repeat: true
        running: true
        onTriggered: {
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
