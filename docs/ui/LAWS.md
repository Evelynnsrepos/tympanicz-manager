# UI design laws

Part of the [UI plan](../UI-PLAN.md). These are the rules every screen follows. Each law has a
short reason and a **check**, so a reviewer (human or agent) can tell whether a change obeys it.
A change that breaks a law either fixes the screen or changes this file in the same PR, with a
reason.

The visual rules of [design-language.md](../design-language.md) (Forest, the rice standard) still
apply. These laws add structure, behaviour and motion on top.

Law ids are stable. Reference them in reviews and commits, like "breaks A1".

---

## S: Structure

**S1. Every screen has one job.** A screen answers one question: "what can I play", "what is
playing", "what is on this device". Anything else is a link to the screen that owns it.
*Check:* the screen's header comment in QML names one job.

**S2. Five levels, never deeper.** Destination, view, detail, task, plus stations (MAP.md §1).
A task inside a task swaps content in place; it never stacks a second dialog.
*Check:* no `Dialog`/sheet opens from inside another dialog/sheet.

**S3. One scaffold.** Every destination and detail uses `PageScaffold` (header, wave zone,
toolbar, content). No page builds its own header.
*Check:* grep pages for `Heading { level: 1` outside `PageScaffold`.

**S4. Content first, chrome last.** Cover art is the largest thing on any screen that has one.
Fixed chrome (what stays on screen while the content scrolls: compact header, player bar or
mini player, dock, side channel) takes at most 25 % of the window height on desktop at 768 px,
and 30 % on phones at 800 px. The full header and toolbar scroll away, so they do not count.
*Check:* measure the screenshot after scrolling down.

**S5. Same thing, same shape.** A book, album, show or playlist is always the same tile
(`ItemCard`) at the same size in grids and shelves, and the same row (`ItemRow`) in lists.
*Check:* no page defines its own cover delegate.

## N: Navigation

**N1. Always know where you are.** The current destination has the accent line in the taskbar
or dock; the current view has the accent line in its tabs. A detail or station shows its kind
and name in the header.
*Check:* screenshot every page with nothing hovered; one line per bar, never zero, never two.

**N2. Back always works and always means one step.** Esc, the Android back gesture, the mouse
back button and swipe down on a sheet all close exactly one level. Back never loses typed text
without asking.
*Check:* INPUT.md back table; the UI smoke test presses Esc on every level.

**N3. Player within one step.** While something is loaded, the player bar (desktop) or mini
player (phone) is visible on every L0, L1 and L2 screen, including above a full-screen L2 sheet
on phones. Only the reader, Now playing (both shells) and first-run setup hide it.
*Check:* `--ui-test` with a loaded item visits each page and asserts the bar is visible.

**N4. A thing lives with its source.** ABS playlists in Library, music playlists in Music,
Get music under Music. Playlists that mix music sources have their own tab there, Mixes. Mixed views (Home, Search, Downloads) link back to the owner.
*Check:* MAP.md tree; each new feature is added there before it is built.

**N5. Names are doors.** Author, narrator, series, album and artist names are links wherever
they appear (cards, details, player, search). They look like text, with a hover underline on
desktop and a 44 px tap target on phones.
*Check:* grep for author/series text that is a plain `Text`.

**N6. Nothing is only reachable by hover, gesture or shortcut.** Every hover peek, swipe and
key has a visible button or menu equivalent.
*Check:* INPUT.md lists a visible trigger for each.

**N7. Remember the place.** Each destination remembers its view, sort, filter and scroll
position for the session. Coming back puts you where you left.
*Check:* switch away and back in the smoke test; scroll offset is unchanged.

## A: Actions

**A1. Same item, same actions, everywhere.** Every playable item offers the same action set,
in the same order, in its context menu, detail sheet and search result:
Play · Play next · Add to queue · Add to playlist… · Download / Remove download · Like / Unlike · Mark played / not played · Go to … (author,
album, show) · Details. Items that cannot do one (a YouTube result cannot download) leave it out
instead of greying it out.
*Check:* one `ItemActions` model in C++ builds the list; QML never hand-writes it.

**A2. One primary action per screen.** The accent-filled button is the one thing the screen is
for (Play, Resume, Download, Sign in). Everything else is an outline or icon button.
*Check:* at most one `TButton { primary: true }` visible at a time.

**A3. Right-click and long-press are the same menu.** Desktop right-click, desktop `⋯` button,
phone long-press and phone `⋯` button all open the same context menu.
*Check:* tiles and rows use the shared `ContextMenu` component.

**A4. Undo instead of "are you sure".** Removing from a queue or playlist, removing a download,
clearing a trim: do it at once and show a toast with Undo for 6 s. Ask first only when the loss
is permanent and large (delete all my data, delete the sync account, delete a playlist on the
server), when data leaves the device for the first time (uploading the profile to a sync
server), or when Back would throw away typed text.
Undo needs the real deletion to wait: a removed download is moved aside and deleted when its
toast expires, so Undo never has to download it again.
*Check:* confirmation dialogs exist only for those cases.

**A5. Destructive is never primary.** Delete and sign out use `textMuted` outline buttons and
sit away from the primary action, never in its place.

**A6. Show the result where the action happened.** Pressing Download turns that button into a
progress ring; Add to queue flashes the Up next count in the player. No action reports itself
only in a toast.

## FB: Feedback and states

**FB1. Every list has five states.** Loading, content, empty, offline, and not connected (or
error). Each one is designed (INPUT.md §6). Empty states say what to do next and have a button
for it.
*Check:* each page declares `state` for all five; the smoke test forces each one.

**FB2. Skeletons, not spinners.** Lists and grids show placeholder tiles in the `tile` color
while loading. A spinner appears only inside a button that is working.

**FB3. Within 100 ms, something moves.** Every press gives visible feedback (scale 1.03, color,
ripple of the accent line) inside 100 ms, even if the result takes longer.

**FB4. One banner for the whole app.** Global conditions (offline, server unreachable, syncing
N changes) share one pill under the player bar's top edge. Errors about one action show next to
that action.

**FB5. Never block the player.** Loading, syncing or downloading never stops playback, pauses
the UI, or covers the player bar.

**FB6. Offline is a mode, not an error.** When offline, Home starts with "On this device", pages
show downloaded items only and say so in the header subtitle, and progress queues silently.

## C: Content and text

**C1. Short words, sentence case.** Body text and buttons in sentence case; titles, navigation
and labels uppercase (design-language.md typography). Buttons are verbs: "Download", not "OK".

**C2. Secondary is muted, not smaller.** Second lines use `textMuted` at the same size.

**C3. Times are human.** "1 h 20 min left", "32:30", "-19:55". Never seconds above 99 or
milliseconds.

**C4. Truncate at the end, show the rest on hover or press.** Titles elide with … and show the
full text in a tooltip (desktop) or on long-press (phone).

**C5. Every string through `qsTr`.** No hardcoded user-facing text.

## V: Visual

**V1. Themes are data** (AGENTS.md rule 6). No color, size, radius, blur or duration literal in
QML.
*Check:* `scripts/check-rules.sh` greps for `#[0-9a-f]{6}` and bare `duration:` numbers in `qml/`.

**V2. Decoration never crosses text.** Waves stay in the wave zones; glow only on the hero
(disc, big cover, wave progress); the station title is below the content's contrast.
*Check:* screenshot review; text has nothing drawn behind it except its surface.

**V3. One accent line for selection.** Selection is the 3 px glowing line. No filled pills for
navigation. Chips may fill when they are filters that are on.

**V4. Themed controls only.** Every control is a `T*` component (`TButton`, `TComboBox`,
`TCheckBox`, `TField`, `TSpinBox`, `Level`, `TSwitch`). Stock Qt controls never appear.
*Check:* `check-rules.sh` fails on `ComboBox {`, `CheckBox {`, `Slider {`, `Switch {` outside
`qml/components/`.

**V5. Icons are Lucide line icons.** Never emoji or text glyphs (design-language.md). The play
button is the only solid icon.

**V6. Contrast.** Text on its surface meets WCAG AA (4.5:1 body, 3:1 for titles). The theme
editor warns when a color choice breaks it; generated palettes adjust `textMuted` until it passes.

## M: Motion

**M1. Every duration through `Theme.ms()`.** Three lengths: short (120), medium (240),
long (420). Three curves: ease, easeIn, sweep. No springs, no overshoot.

**M2. Motion explains space.** Things move from where they come from: sheets rise from the
bottom, peeks grow from the taskbar, the Now playing cover grows from the player bar cover,
the parked card shrinks toward its corner.

**M3. Reduced motion is respected.** With the OS setting on (where the platform reports it) or
`motion.reduce` set, every movement becomes a fade of `short` length, and the disc stops spinning.

**M4. Nothing animates off screen.** Hidden items stop their timers and animations; stations
and heavy pages unload when closed (x-shell's loader rule).

**M5. Continuous beats bouncy.** Progress, lyric fill and the disc move at constant speed.
Only state changes use curves.

## P: Platform

**P1. Phones are touch first.** Targets ≥ 44 px, primary actions in the bottom half, no hover
needed, swipe gestures always paired with a button (N6).

**P2. Desktops are keyboard complete.** Every action is reachable by keyboard; focus is
visible as the accent line or an accent outline (INPUT.md §2).

**P3. Respect the system.** Safe areas and the gesture bar on phones, system tray and media
keys on desktop, the OS reduced-motion and high-contrast settings, and the system palette when
the theme follows it.

**P4. The window class decides, not the OS.** Layout follows `App.windowClass` (compact,
medium, expanded, wide). A narrow desktop window gets the phone layout; a tablet in landscape
gets the medium layout.

## X: Accessibility

**X1. Everything has a name.** Every button and icon sets `Accessible.name`. Icon-only buttons
have a tooltip with the same text.

**X2. Focus order follows reading order.** Left to right, top to bottom, taskbar first.

**X3. Text scales.** All sizes derive from `font.size`; the layout holds at 1.5× without
clipping.

**X4. Don't rely on color alone.** Toggles have the dot as well as the color; states have text.

## R: Performance

**R1. 60 fps while scrolling** on a mid-range phone. Covers load at the size shown, from the
image cache.

**R2. First screen within 1 s** from the cache, before the network answers.

**R3. Only what is on screen does work** (M4). Lyrics, stats and the Get music queue poll only
while visible.
