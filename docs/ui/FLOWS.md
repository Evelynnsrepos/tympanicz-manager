# UI flows

Part of the [UI plan](../UI-PLAN.md). Each flow is one task a person does, step by step, on
desktop (D) and phone (P). The places named here are defined in [MAP.md](MAP.md), and law ids
(like A1) point to [LAWS.md](LAWS.md).

Every flow lists:
- **Doors**: every way into it.
- **Steps**.
- **Done when**: what the screen shows at the end.
- **Goes wrong**: the failure cases and what the UI does.
- **Test**: what the UI smoke test or a manual run must confirm.

---

## F1. First run

**Doors:** first launch; Settings › Account & data › Delete all my data (which restarts here).

1. **Welcome** (full-bleed gradient, the pink mark, waves as a vertical river). One button:
   "Get started". The splash (design-language.md) is this screen's first frame.
2. **Create your account**: name field, "I have my own sync server" switch (opens the sync form
   inline, F19). Primary: "Create account".
3. **Audiobookshelf**: address, username, password. Primary: "Sign in". Secondary: "Skip for now".
   On success the step shows "Signed in as …" with a check, and Next becomes primary.
4. **Music server**: Navidrome address and login, then the optional Get music address and token.
   Primary: "Connect". Secondary: "Skip for now".
5. **Pick a look** ◆: the Quick look row (mode, accent, type) on a live preview of Home. Primary:
   "Finish".
6. Lands on Home. If nothing was connected, Home shows the "Connect a server" empty state.

- **Step indicator:** "Step 2 of 4" plus a row of dots, with Back on every step but the first.
- **Goes wrong:** a wrong address shows inline under the field ("Can't reach 192.168.1.5:13378.
  Is the server on?"). A wrong password says so. Typing a LAN address without a scheme uses
  http (existing behaviour).
- **Logins persist** (project rule): every login here goes to the keychain and is never asked
  for again on the next start.
- **Test:** `--setup-test` reaches each step; skip-all lands on Home's empty state.

## F2. Resume listening

**Doors:** Home › Continue; player bar play button (last item, after a restart); tray / media
key play; phone lock-screen ○.

1. D/P: Home opens with Continue first. Each tile shows a progress pill and, on hover (D) or
   always (P), a round play button on the cover.
2. Pressing play on the cover starts playback right there (law FB3: feedback within 100 ms). The player
   bar slides in if it was hidden, and the cover's play button becomes a pause button.
3. Pressing the tile itself (not its play button) opens the item detail (L2).

- **Done when:** the player bar shows the item, the chapter, and the position it resumed at.
- **Goes wrong:** if the server is unreachable and the item is downloaded, it plays from the
  device and progress queues (law FB6). Items that are not downloaded are not shown while
  offline (F8), so Continue only offers what can play.
- **Test:** resume position equals the server's position within 1 s.

## F3. Find and start something new

**Doors:** Library; Search; cross-links (N5); Home shelves.

1. D: Library › AUDIOBOOKS tab › Series chip → grid of series tiles (stacked covers).
   P: Library (dock) › same tabs and chips, 3 columns.
2. Open a series → series detail (L2): books in series order, "Play all", "Shuffle".
3. Open a book → book detail (L2, stacked on the series sheet's history, not on top visually:
   the sheet's content swaps with a slide and a back arrow).
4. Detail shows: cover, title, author (link), narrator (link), series and number (link),
   duration, progress, the primary action (Play / Resume / Read), the action row (A1),
   description, chapters, bookmarks, trims summary.
5. Play → playback starts and the sheet stays open. A second press on the cover, or the expand
   button in the player, opens Now playing.

- **Sort & filter:** D: a sort dropdown and filter button in the toolbar. P: one "Sort & filter"
  button opens an L3 bottom sheet. Both remember their choice per library (N7).
- **Done when:** the item is playing and Back returns to the series, then to the grid at the same
  scroll position.
- **Goes wrong:** an empty library shows "Nothing in this library yet" with a link to the ABS web
  UI. An empty filter result shows "No books match" and "Clear filters".
- **Test:** open → back → back lands on the grid with the same offset.

## F4. Now playing

**Doors:** player bar expand button, player bar cover, Ctrl+↓ (D); mini player tap or swipe up (P);
tray "Show"; a notification tap ○.

D (station south):
1. The page shrinks into the parked card (top-right). The cover grows from the player bar cover
   into the left column (M2). The right panel opens on the default tab for the kind: chapters for
   books, lyrics for music, show notes for podcasts.
2. Controls: seek (wavy), transport, Speed / Sleep / Volume levels, + Bookmark, Edit trims, `⋯`.
3. Close: Esc, Ctrl+↑, click the parked card, or the collapse button top-left.

P (full-screen sheet):
1. The disc grows into the cover. Below it: title, author (link), chapter, seek, transport.
2. A row of three round buttons: Speed, Sleep, `⋯`. Each opens a bottom sheet with its Level.
3. The "Up next · Chapters · Lyrics" handle row opens the lists sheet (tap it, or swipe up on
   it; never a swipe from the screen's bottom edge, which is the system home gesture).
4. Swipe down or Back closes.

**Sleep timer**, both shells: choosing minutes starts the countdown at once (Roll digits in the
player bar). "End of chapter" and "+5 min" are pills beside the level. The last
`Sleep timer fade` seconds fade out. Off is the level's first segment.

**Speed:** the level runs from 0.5× to 3× in 0.05 steps, snapping to the marked presets
(0.75, 1, 1.25, 1.5, 1.75, 2, 2.5, 3). The value is saved per book (existing behaviour); the
level shows "saved for this book" under it.

- **Done when:** closing returns to exactly the screen and scroll position it opened from.
- **Test:** open/close from Home, Library detail and Search; the origin is restored each time.

## F5. Queue (Up next)

**Doors:** item actions Play next / Add to queue (A1); Now playing › Up next tab; Q key (D);
the handle row in Now playing (P). Each channel has its own queue (CHANNELS.md §2); the tab
shows the queue of the channel on screen.

1. "Play next" inserts after the current item; "Add to queue" appends. The Up next count in the
   player flashes and increments (A6).
2. Up next tab: the current item on top (accent line), then the queue. Each row has a drag handle
   (D: drag, P: long-press then drag), and a `⋯` menu with Remove, Go to….
3. Swipe a row left (P) or press Delete (D) to remove it, with an Undo toast (A4).
4. "Clear" at the top of the list, with Undo.
5. Shuffle and repeat toggles sit in the tab header as well as in the player bar.

- **Goes wrong:** adding an item that is not playable offline while offline adds it with a
  cloud-off icon; it is skipped when reached, with a toast.
- **Test:** reorder persists after restart; Undo restores the exact position.

## F6. Two channels (music beside speech)

**Doors:** start music while an audiobook, podcast or read-aloud plays (or the other way round).

The full design is [CHANNELS.md](CHANNELS.md). In short:

1. Two channels, **Speech** and **Music**, each with its own item, queue, volume and play state.
2. Starting the other kind follows the listening mode: **One at a time** (default) pauses the
   other channel, **Both together** keeps it playing with music ducked. A toast offers the other
   mode the first time.
3. One channel has **focus**: it fills the player bar or the mini player's big row and gets
   media keys, lock screen and shortcuts. Tapping the other channel's title swaps focus.
4. Phone: the mini player becomes a two-row card with a play/pause per row. Now playing gets
   SPEECH · MUSIC tabs, and the **Mixer** sheet holds both volumes, the mode and the ducking.
   Desktop: player bar + side strip, with the Mixer as a popover on the volume icon.
5. Headphones out or a call pauses both. The sleep timer covers both unless scoped.

- **Test:** the ten checks in CHANNELS.md §10.

## F7. Trims

**Doors:** Now playing › Edit trims; item detail › "2 trims" (a door, MAP.md nesting rule 5); item `⋯` › Edit trims.

1. Edit mode turns the seek bar into a timeline (taller, with the trims drawn as hatched regions
   in `accentAlt` at low opacity). The rest of the station dims.
2. Quick actions: "Skip intro (up to now)", "Skip outro (from now)", "Mark cut start" → "Cut to
   here", "Keep only: mark start" → "Keep only up to here".
3. Each trim row: range, crossfade level (0–5 s), Preview (plays 3 s before to 3 s after),
   Remove (Undo, A4).
4. Done (primary) or Esc leaves edit mode. Trims apply at once and on every later play.

- **Phone:** the editor is a bottom sheet over Now playing with the same timeline, full width.
- **Test:** a trim set to skip 0:00–0:30 starts the next play at 0:30 with the set crossfade.

## F8. Downloads and offline

**Doors:** item action Download; album / playlist Download; Downloads destination; offline mode.

1. Pressing Download turns the button into a progress ring (A6). The Downloads taskbar entry
   gets a small ring too. Hovering it (D) peeks the active download.
2. Downloads shows: storage bar, Active (cancel), then On this device grouped by kind.
3. Remove download: Undo toast (A4). "Delete when finished" (Settings) removes it after the
   item is marked finished, with a toast that can undo.
4. **Going offline:** the banner (law FB4) says "Offline. Showing what's on this device".
   Home starts with On this device; Library and Music show downloaded items only, with a
   subtitle "Offline · 12 downloaded"; non-downloaded tiles are hidden, not greyed. Progress
   queues and the banner shows "3 changes to sync".
5. **Coming back online:** the banner says "Back online. Synced 3 changes" for 4 s, then goes.

- **Part of a book:** "Download part…" in the item detail: the next 1, 3 or 5 hours, the rest, or chosen
  chapters. The detail and Downloads show which stretches are here. Offline, playback starts at the next
  stretch that is here when the place itself isn't.
- **Goes wrong:** storage limit reached → the download does not start, and the button says
  "Storage full", with a link to Downloads.
- **Test:** turn the network off mid-download; it pauses and resumes on reconnect.

## F9. Podcasts

**Doors:** Library › PODCASTS tab; Home's "New episodes" shelf; Search.

1. Show grid; a pink `accentAlt` dot marks shows with unplayed new episodes. The podcast button in the toolbar
   (and in the empty library) opens **Find podcasts** (L3): a name or a link to a feed, then Subscribe.
2. Show detail (L2): cover, title, description, Subscribe / Unsubscribe, "Keep new episodes on this device", then
   the episode list, newest first. Filter chips: All · Unplayed · Downloaded · Not on your server (admins: older
   episodes from the feed, each with Get).
3. Episode row: title, date, length or place, played, play, download, `⋯` (A1). A show itself doesn't play: its
   play button opens it.
4. Episode detail is not a level of its own. Pressing an episode's title expands its notes in
   the row (accordion), keeping S2.
5. ○ Playing an episode makes Now playing default to Show notes.

**Goes wrong:** the server can't read the feed or fetch an episode → a toast says so.
**Test:** subscribe to a feed; 3 episodes arrive. Mark one as played offline; after reconnecting it is played on the server.

## F10. Ebooks

**Doors:** item detail › Read; Home › Continue (reading progress shown as a ring);
Library filter "Ebooks"; Downloads.

1. Read opens the Reader station: chapter text in theme colors, no waves, no glow.
2. Top bar (auto-hides while reading, comes back on tap or mouse move): Close, chapter title,
   TOC (L3 sheet), font size (− / +), Listen, `⋯` (Make audiobook…).
3. Bottom: "‹ Previous · 3 of 24 · Next ›". Position saves as you scroll and syncs as a
   percentage (existing).
4. **Listen** starts read-aloud on the speech channel. While the reader is open its controls
   (play/pause, speed, voice) sit in the reader's own bottom bar; after closing the reader it is
   in the player bar like any item. ◆ The current word or sentence is underlined in accent, using
   `QTextToSpeech::sayingWord` (Qt 6.6+); voices that do not report positions just skip this.
5. **Make audiobook…** opens the L3 dialog (voice engine, model, Start). After Start the dialog
   can close; progress shows in Create and Downloads. The introduction and first chapter are made, later
   chapters as you get close to them (or from Create: next chapter, all chapters). **Choose chapters…** makes
   nothing yet and opens the chapter list. **Stop** keeps finished chapters; **Go on** continues with the one that was interrupted.
   For a PDF or text file on this device: Create › Choose a PDF or text file….
6. PDF and other formats open in the system viewer, with a toast "Opened in your PDF viewer".

## F11. My music

**Doors:** Music › MY MUSIC; Home music shelf; Search.

1. Chips: Albums · Playlists · Liked songs · On this device; ○ Artists · Songs. Sort in the toolbar (newest, A–Z, artist, most
   played, recently played, random).
2. Album detail (L2): cover, artist (link), year, tracks with numbers and lengths, Play,
   Shuffle, Download (ring). Each track has the A1 menu.
3. Artist detail (L2): albums grid, top songs list, Play all, Shuffle.
4. Playlist detail (L2): tracks, Play, Shuffle, Keep offline (also for albums and Liked songs).
5. Stream quality ("Stream as AAC") is in Settings › Connections › Music server, not here (MAP.md nesting
   rule 3: it is a default).

- **Not connected:** the inline connect card (MAP.md nesting rule 4) instead of the grid.

## F12. Get music

**Doors:** Music › GET MUSIC; "Not finding it? Get it" link at the end of Music search results ◆.

1. Paste box (multi-line), optional playlist name, "Cut non-music parts" switch,
   Download (primary) and Follow.
2. After Download, the Queue sub-tab opens with the new rows (state chips: waiting,
   downloading, needs your pick, done, already had it, failed, cancelled).
3. Unsure matches move to Review (n). Each shows the candidates; "Use this" or "Skip".
4. Follow adds the link to Following with its interval; "Stop following" with Undo.
5. Import list… and Import Spotify… are L3 dialogs that end on the Queue tab.
6. Finished songs appear in My music after Navidrome scans; the row's "done" state links to the
   album when the fetch service reports which album it landed in; otherwise to My music › Newest.

- **Polling:** the queue polls only while this tab is visible (R3).
- **Notice:** the YouTube terms note stays as a one-line muted caption with a "Why?" link.

## F13. YouTube

**Doors:** Music › YOUTUBE; Search scope "YouTube".

1. Search field, results list (rows, not tiles, because YouTube art is 16:9).
2. Row: play, `⋯` (Play next, Add to queue; no Download, A1).
3. "Play all" plays the results as a queue.

- **Not configured:** the inline Invidious card.
- **Goes wrong:** an instance that fails shows "This Invidious instance didn't answer" with
  "Try another" (opens the card).

## F14. Search

**Doors:** taskbar search icon or Ctrl+F (D); dock Search (P). (Not "just start typing": single-key shortcuts own those keys.)

1. The Search station opens with the field focused and recent searches below.
2. Results arrive per source as they come: Library, Music, YouTube, On this device. Each
   group shows 5 and "Show all", which opens that source's view filtered by the query.
3. Scope chips narrow to one source. The keyboard moves through results with ↑↓, Enter plays,
   Shift+Enter opens the detail.

- **Offline:** only On this device answers; the other groups say "Offline".

## F15. Playlists

**Doors:** item action "Add to playlist…"; Library › Playlists chip; Music › Playlists chip.

1. "Add to playlist…" opens an L3 sheet listing the playlists of the item's own source (N4),
   with "New playlist" at the top. "New playlist" swaps the sheet content to a name field
   (S2), then adds and closes.
2. A toast says "Added to Road trip" with "Open".
   Songs from the music server and YouTube go into the same playlists (Music › Mixes).
3. Playlist detail: Play, Shuffle, entries (drag to reorder ○, swipe or Delete to remove with
   Undo), `⋯` › Delete playlist (asks first, A4).

## F16. Lyrics

**Doors:** Now playing › Lyrics tab (default for music); L key (D).

1. Synced lyrics: the current line fills left to right as it is sung (x-shell), the next line
   is muted, and the list keeps the current line in the upper third.
2. Click or tap a line to seek there.
3. Plain lyrics: shown as text, no fill. None found: "No lyrics found" and the source (LRCLIB).
4. Wide desktop: the current line also runs in the player bar as the desk line.

## F17. Make it yours (theme)

**Doors:** Settings › Appearance; right-click on the taskbar › Appearance… (D); first run step 5.

1. Quick look row: Dark / Light, five accent swatches, type preset. Changes apply live.
2. Themes grid: built-in and saved themes as small previews of Home. Click to apply.
3. "Edit theme" opens the editor as a side panel (D) or full sheet (P), with the app live
   behind it. Sections: Background image · Colors · Transparency & blur · Shape · Type ·
   Decorations · Motion.
4. Background image: paste a link (Imgur pages work) or Browse. "Generate colors from image"
   is on by default for a new image.
5. Save as (name), Export, Import.
6. Install a theme: paste a GitHub link in Quick look. It applies at once; installed themes get
   Update and Remove there ([THEMES.md](../THEMES.md)).

- **Guardrails:** contrast warning inline (V6); a broken image link shows the error under the
  field and keeps the old image.

## F18. Connections and accounts

**Doors:** Settings › Connections; account ring (D) / More header (P); inline connect cards.

1. Audiobookshelf: list of saved accounts, the active one marked. Switch (instant, the app
   reloads Home), Sign out, Add another (L3 sign-in).
2. Music server, Get music and YouTube: one card each, same layout: address, status dot,
   sign in or out.
3. The account ring opens a small menu: the profile name, accounts to switch to, Settings.

- **Logins never expire from the user's view.** If a token expires, the app signs in again
  with the stored login, silently. Only if that fails does the connection's card show
  "Sign in again", and the banner says which server needs it.

## F19. Sync server

**Doors:** Settings › Account & data › Sync server; first run step 2.

1. Address, username, password, invite code (for a new account). "Link this profile" or "Sign
   in to existing account".
2. Before uploading, the existing "Upload this profile?" confirmation lists what is sent
   (this is a permanent data share, so A4 allows the question).
3. Linked state: "Synced as … on …", last sync time, Sync now, Export server data…, Sign out,
   Delete account on server… (asks first).

## F20. Your data

**Doors:** Settings › Account & data.

1. Export my data… → file picker → JSON, then a toast "Saved".
2. Delete all my data… → confirmation that lists what goes and what stays → app closes and
   restarts at F1.

## F21. Stats

**Doors:** Stats destination; account ring menu ◆.

1. Total, Today, Day streak as large Roll numbers; last 7 days chart; Most listened list
   (rows with A1 menus).
2. Offline: "Stats need a connection to your server" empty state.

## F22. Yearly wrapped

**Doors:** "Your year, wrapped" on Stats; a button on Home in December and January, until it was opened.

1. One card at a time over the whole window. Next and back: tap right or left, swipe, arrow keys, buttons beside the card on desktop.
   Cards without anything to tell are left out. The year is chosen at the top left.
2. Save (this card), Save all (a folder), Copy; on Android Share, Share all, Save. Pictures are 1080 x 1920.
3. On the songs card: Make a playlist → a mix "My top songs 2026" with up to 50 songs, toast with Open.
4. A server that doesn't answer: a line under the card says that something may be missing; without anything at all, Try again.

---

## Flow coverage check

Every feature in [FEATURES.md](../FEATURES.md), with its home (MAP.md) and the flow that
covers it. "D" and "P" are the triggers on desktop and phone. Built features must pass the flow's
test before the UI rework PRs land. Planned ones only reserve the slot.

| Feature (FEATURES.md) | Home in MAP | Flow | D | P |
|---|---|---|---|---|
| Log in, remember session | Settings › Connections | F1, F18 | ✓ | ✓ |
| Multiple servers and users | Settings › Connections, account ring | F18 | ✓ | ✓ |
| Browse, search, sort libraries | Library | F3 | ✓ | ✓ |
| Author, series, narrator, genre | Library chips | F3 | ✓ | ✓ |
| Collections | Library › Collections chip | F3 | ✓ | ✓ |
| Stream audiobooks and podcasts | Player | F2, F9 | ✓ | ✓ |
| Progress sync, home shelves | Home | F2 | ✓ | ✓ |
| Offline downloads, limit, auto-delete | Downloads, Settings › Downloads | F8 | ✓ | ✓ |
| Offline progress | Banner, sync queue | F8 | ✓ | ✓ |
| Speed per book | Now playing › Speed | F4 | ✓ | ✓ |
| Skip amounts, chapter list | Settings › Playback; Now playing › Chapters | F4 | ✓ | ✓ |
| Sleep timer (time, end of chapter, fade, +5) | Now playing › Sleep | F4 | ✓ | ✓ |
| ○ Shake to extend sleep | Phone only, sensor | F4 | – | ○ |
| Bookmarks | Now playing › + Bookmark, Bookmarks tab; detail | F4 | ✓ | ✓ |
| Media keys, MPRIS, tray | System surfaces | F6 rule | ✓ | ○ |
| Follow system theme, theme files, background image, palette from image, translucency | Settings › Appearance | F17 | ✓ | ✓ |
| Theme editor, save/import/export | Settings › Appearance › Edit theme | F17 | ✓ | ✓ |
| Accent from cover | Theme editor › Colors | F17 | ✓ | ✓ |
| Light, dark, AMOLED | Quick look | F17 | ✓ | ✓ |
| Lock screen / notification, Android Auto | System surfaces | CHANNELS.md §6 | – | ✓ |
| ○ Widgets | System surfaces | – | – | ○ |
| EPUB reader | Reader station | F10 | ✓ | ✓ |
| PDF and others in system viewer | Reader door | F10 | ✓ | ✓ |
| Read aloud | Reader › Listen | F10 | ✓ | ✓ |
| Music beside speech, ducking, per-channel volume | Mini player card / side strip, Mixer; Settings › Playback | F6, CHANNELS.md | ✓ | ✓ |
| EPUB to audiobook | Reader › Make audiobook; Downloads › Making | F10 | ✓ | ✓ |
| Play queue | Now playing › Up next | F5 | ✓ | ✓ |
| Playlists | Library › Playlists; Music › Playlists | F15 | ✓ | ✓ |
| Album and artist browsing | Music › Albums, Artists | F11 | ✓ | ✓ |
| Shuffle, repeat | Player bar, Up next header | F5 | ✓ | ✓ |
| Crossfade | Settings › Playback | – | ✓ | ✓ |
| Audio cleanup | Settings › Playback | – | ✓ | ✓ |
| ○ Equalizer | Settings › Playback | – | ○ | ○ |
| ○ Smart playlists | Music › Playlists (as generated entries) | F15 | ○ | ○ |
| Suggestions | Home › Suggested | F2 | ✓ | ✓ |
| Podcast subscribe, auto-download, mark played | Find podcasts, show detail, episode row | F9 | ✓ | ✓ |
| Listening stats | Stats | F21 | ✓ | ✓ |
| Yearly wrapped | Stats | F22 | ✓ | ✓ |
| Lyrics | Now playing › Lyrics | F16 | ✓ | ✓ |
| Track trims | Now playing › Edit trims | F7 | ✓ | ✓ |
| YouTube Music source | Music › YouTube | F13 | ✓ | ✓ |
| Navidrome music, offline | Music › My music | F11 | ✓ | ✓ |
| Get music, list import, follow, Spotify import | Music › Get music | F12 | ✓ | ✓ |
| ○ Keep playlist offline | Music playlist detail | F11 | ○ | ○ |
| ○ Casting | Now playing, right of volume | F4 | ○ | ○ |
| ○ Last.fm scrobbling | Settings › Connections | F18 | ○ | ○ |
| ○ Share theme as link or QR | Settings › Appearance › Themes `⋯` | F17 | ○ | ○ |
| Local profile, GDPR export/delete | Settings › Account & data | F20 | ✓ | ✓ |
| Sync server | Settings › Account & data › Sync server | F19 | ✓ | ✓ |
| First-run setup | First run | F1 | ✓ | ✓ |

Every built feature has a desktop and a phone trigger (MAP.md nesting rule 7). The only
shell-specific items are the tray and taskbar side (desktop), shake-to-extend and the Android
system surfaces (phone).
