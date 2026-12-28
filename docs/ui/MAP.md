# UI map: where every feature lives

Part of the [UI plan](../UI-PLAN.md). This is the information architecture: the levels of the
UI, the full feature tree, and the rules for how features nest. [LAWS.md](LAWS.md) has the design
laws, [FLOWS.md](FLOWS.md) walks through each task step by step, and [INPUT.md](INPUT.md) covers
keys, gestures and screen states.

Status: proposal. Paths written like `Library › Series › item` are what the user taps or clicks.

---

## 1. The five levels

Everything in the app sits on exactly one level. A level only opens things from the level below
it, and Back (Esc, the Android back gesture, swipe down on a sheet) always closes one level.

| Level | Name | What it is | Desktop | Phone | Back goes to |
|---|---|---|---|---|---|
| L0 | **Destination** | A top-level place: Home, Library, Music, Downloads, Stats, Settings | Taskbar entry | Dock entry (or More) | Nowhere. Desktop: Esc does nothing. Android: Back sends the app to the background, playback keeps going |
| L1 | **View** | A tab or browse mode inside a destination: Library › Series, Music › Albums | LineTabs + chips in the page header | Same, in the page header | Never pushes history. Desktop: Esc does nothing. Android: Back goes to Home first |
| L2 | **Detail** | One thing: a book, album, show, series, author, playlist | Sheet sliding up over the page | Full-screen sheet | The view it came from, scroll position kept |
| L3 | **Task** | A focused job on that thing: trim editor, make audiobook, add to playlist, sort and filter, theme editor | Dialog or side panel | Bottom sheet | The detail or station it came from |
| S | **Station** | A full-window place outside the page tree: Now playing (south), Search (north), Reader (east, while a book is open) | Camera move on the Stage | Full-screen sheet | The level it was opened from |

Stations sit beside the levels, not under them. A station can be opened from any level, and it
remembers where it came from. Stations can open L3 tasks (for example, the trim editor from Now
playing) but not L2 details. Tapping the author's name in Now playing closes the station, then
opens the author's L2 detail in Library.

**Depth limit**: nothing is deeper than L3. If a task needs a sub-task (for example, "New
playlist" inside "Add to playlist"), it swaps the sheet's content in place and keeps a back arrow.
It never stacks a second dialog.

## 2. Destinations

| Destination | Desktop taskbar | Phone | Purpose |
|---|---|---|---|
| Home | Entry 1 | Dock 1 | What to play next, across every source |
| Library | Entry 2 | Dock 2 | Everything from Audiobookshelf: audiobooks, podcasts, ebooks, ABS playlists and collections |
| Music | Entry 3 | Dock 3 | Your own music server, YouTube and Get music |
| Search | Search icon at the top of the taskbar, Ctrl+F (it is a station) | Dock 4 (station) | One search over every source |
| Create | Entry 4 | More › Create audiobook | Make an audiobook from a PDF or text file, and the ones made before |
| Downloads | Entry 5 | More › Downloads | Everything stored on this device |
| Stats | Entry 6 | More › Stats | Listening history and numbers, and the door to the yearly wrapped |
| Other devices | – | More › Other devices, or the line above the mini player while one plays | Control what plays on the computer (a sheet, L3) |
| Settings | Bottom of the taskbar | More › Settings | Connections, playback, appearance, data |
| Account | Ring at the very bottom of the taskbar | More (header row) | Who you are, switching accounts |

**Changes from today:**
- *Playlists* stops being a destination. ABS playlists and collections become Library views, and
  music playlists stay in Music. Rule: a playlist lives with the source that stores it (law N4).
- *YouTube* stops being a destination. It becomes Music › YouTube, next to Get music, because
  both are ways to get music.
- Podcasts and ebooks are not destinations. They are ABS libraries, so they appear as Library
  tabs (see below).

## 3. The feature tree

`●` exists today and moves here. `○` is planned in FEATURES.md and gets its slot now, so it does
not need a new place later. `◆` is new in this plan.

```
HOME (L0)
├─ Header: greeting, name, date                                     ●
├─ Offline shelf "On this device" (first when offline)              ◆
├─ Continue (all kinds, progress pill on cover)                     ●
├─ Suggested for you (on-device history)                            ●
├─ Recently added (per ABS library)                                 ●
├─ One shelf per source you have: Music newest, Podcasts new eps    ◆
└─ Empty state: "Connect a server" → Settings › Connections         ◆

LIBRARY (L0)
├─ Tabs (L1): one per ABS library, in server order                  ●
│   e.g. AUDIOBOOKS · PODCASTS · EBOOKS (names come from the server)
├─ Library switcher when more than 4 libraries: "More ▾" in tabs    ◆
├─ Browse chips (L1): All · Authors · Series · Narrators · Genres
│                    · Collections · Playlists                       ● (Collections, Playlists moved in)
├─ Toolbar: search in library · Sort & filter (L3 sheet) · Add files (L3 sheet, desktop) · Find podcasts (L3 sheet, podcast libraries) · Play all · Shuffle   ●
│   Sort: title, author, series, recently added, ○ duration, ○ progress
│   Filter: downloaded, ○ finished / unfinished, ○ format (audio / ebook)
├─ Grid of items
│   └─ ITEM DETAIL (L2): book / podcast show
│       ├─ Cover, title, author(s) → author detail, narrator(s), series → series detail
│       ├─ Primary action: Play / Resume  (Read for ebooks; both if it has both)
│       ├─ Item actions (law A1): Play next · Add to queue · Add to playlist… (L3)
│       │                         · Download / Remove download · Mark finished · Share link ○
│       ├─ Description, chapters count, duration, progress
│       ├─ Chapters list (tap → play from there)                    ◆
│       ├─ Bookmarks list (tap → play from there)                   ◆
│       ├─ Trims summary "2 trims" → trim editor (L3)               ◆
│       └─ Podcast show only: episode list
│           ├─ Episode row: mark played, play, download, menu; notes under the title
│           └─ Subscribe, keep new episodes on this device, older episodes from the feed
├─ AUTHOR / SERIES / NARRATOR / GENRE / COLLECTION DETAIL (L2): grid of its items, Play all, Shuffle   ●
└─ ABS PLAYLIST DETAIL (L2): entries, reorder ○, remove, play, shuffle, delete playlist   ●

MUSIC (L0)
├─ Tabs (L1): MY MUSIC · MIXES · YOUTUBE · GET MUSIC                        ●
├─ MY MUSIC (Navidrome / Subsonic)
│   ├─ Chips (L1): Albums · Artists ◆ · Playlists · Songs ◆
│   ├─ Toolbar: search songs · Add files (L3 sheet, desktop) · Sort (newest, A–Z, artist, most played, recently played, random) · Play all · Shuffle   ●
│   ├─ ALBUM DETAIL (L2): tracks, play, shuffle, download / remove, item actions per track   ●
│   ├─ ARTIST DETAIL (L2): albums, top songs ◆
│   ├─ PLAYLIST DETAIL (L2): tracks, play, shuffle, download, ○ keep offline toggle
│   └─ Not connected: inline connect card (same component as Settings) ◆
├─ MIXES (own playlists: music server and YouTube songs together)
│   ├─ New playlist · Import from Spotify… (L3) · list of playlists   ●
│   └─ MIX DETAIL (L2): rename, play, shuffle, find missing songs, move up, remove (Undo), delete (Undo)   ●
├─ YOUTUBE (Invidious)
│   ├─ Search box, results list, Play all, item actions per result   ●
│   └─ Not configured: inline instance card                          ●
└─ GET MUSIC (tympanicz-fetch)
    ├─ Paste box (links, searches, lists), playlist name, cut non-music, Download, Follow   ●
    ├─ Import list… (L3) · Import Spotify… (L3)                     ●
    ├─ Sub-tabs (L1): Queue · Review (n) · Following (n)              ●
    │   ├─ Queue: rows with state, cancel, retry failed              ●
    │   ├─ Review: unsure matches, "Use this" / "Skip"               ●
    │   └─ Following: playlists/channels, interval, stop following   ●
    └─ Not connected: inline token card                               ●

SEARCH (station)
├─ One field, scope chips: All · Library · Music · YouTube · On this device   ◆
├─ Results grouped by source, 5 per group, "Show all" → the source's view with the query   ◆
├─ Recent searches (local only, clearable)                           ◆
└─ Result rows carry the item actions (law A1)

CREATE (L0)
├─ Choose a PDF or text file… → L3 dialog (voice, Start)            ●
├─ The audiobook being made: status, progress, cancel               ●
├─ Put them on Audiobookshelf (on/off), library                     ●
├─ Each made book: chapters made, stop, go on, chapter list (L3: make one, from here on, all), cover (paste, choose)   ●
└─ Made on this device: play, remove (also in Downloads)            ●

DOWNLOADS (L0)
├─ Storage bar: used / limit, "Change limit" → Settings › Downloads ◆
├─ Active: queue with progress, cancel                              ●
├─ Make an audiobook… → Create                                      ●
├─ Generated audiobooks in progress, cancel                         ●
├─ On this device, grouped: Audiobooks · Podcasts · Music · Made from ebooks   ●
│   └─ Row: play, remove, open detail (L2)
└─ Empty state                                                      ●

STATS (L0)
├─ Total, today, day streak, last 7 days chart, most listened       ●
└─ ○ Per kind split (books / music / podcasts)

SETTINGS (L0)  — left list (L1), section on the right; phone: list, then section full-screen
├─ Account & data
│   ├─ Profile: name, profile id                                    ●
│   ├─ Sync server (link, sign in, sync now, export, delete, sign out)   ●
│   └─ Export my data… · Delete all my data… (L3 confirm)           ●
├─ Connections
│   ├─ Audiobookshelf accounts: list, switch, sign out, add (L3 sign-in)   ●
│   ├─ Music server (Navidrome): address, sign in / out, stream as AAC   ● (moved from Music page)
│   ├─ Get music service: address, token                             ● (moved from Get music page)
│   └─ YouTube: Invidious instance                                   ● (moved from YouTube page)
├─ Playback
│   ├─ Skip back / forward seconds, sleep fade, crossfade, gapless, even loudness   ●
│   ├─ Two channels: listening mode ◆, duck music under speech, duck level   ●
│   ├─ Audio cleanup: keep pitch, clearer voice, leveler, hum/hiss, speed through silences   ●
│   └─ ○ Equalizer
├─ Downloads: storage limit, delete when finished                    ●
├─ Read4U (computers; also in the audiobook dialog): my settings or just for Tympanicz, program, voice, runs on, cloning   ●
├─ Appearance
│   ├─ Quick look: mode, 5 accents, type preset                      ◆
│   ├─ Themes: built-in and saved, import, export                    ●
│   ├─ Theme editor (L3 side panel with live preview):              ●
│   │   background image · colors · transparency & blur · shape · type · decorations · motion ◆
│   └─ Desktop: taskbar side, keep playing in tray                    ●
└─ About: version, licenses, links                                   ◆

PLAYER (always present when something is loaded)
├─ Player bar (desktop) / mini player (phone)                       ●
│   cover · title · chapter · transport · seek · speed · sleep · expand
├─ Two channels, Speech and Music (CHANNELS.md)                        ● (reworked)
│   ├─ Focus: which channel is in front; swap by tapping the other's title   ◆
│   ├─ Phone: two-row mini player card · desktop: side strip           ●
│   ├─ Mixer (phone sheet / desktop popover): both volumes, mode, ducking, pause both   ◆
│   └─ Listening mode: one at a time / both together                   ◆
└─ NOW PLAYING (station)
    ├─ Cover, title, author → author detail, chapter, wavy seek, transport   ●
    ├─ Channel tabs SPEECH · MUSIC when both are loaded                ◆
    ├─ Speed (Level), Sleep (Level + end of chapter + +5 min + scope), Volume (Level; phone: Mixer)   ● (restyled)
    ├─ + Bookmark (icon by the seek bar)                              ●
    ├─ Panel tabs: Up next · Chapters · Bookmarks · Lyrics · Show notes ○   ●
    ├─ Edit trims (L3 editor over the seek bar)                       ●
    ├─ Item actions menu (⋯): add to playlist, download, go to detail ◆
    └─ ○ Cast (Chromecast / DLNA) button, right of volume

READER (station, ebooks)
├─ Chapter text in theme colors, font size, previous / next, TOC (L3 sheet)   ●
├─ Listen (read aloud): speed, voice → plays on the speech channel, shows in the player   ●
└─ Make audiobook… (L3) → progress in Downloads                       ●

SYSTEM SURFACES (outside the window)
├─ Tray menu (desktop): play/pause, next, show, quit                 ●
├─ MPRIS / media keys / macOS Now Playing / Windows hotkeys            ●
├─ Android notification + lock screen, Android Auto                    ●
├─ ○ CarPlay
└─ ○ Home screen widgets

FIRST RUN (before any destination)
└─ Setup: account → Audiobookshelf (skippable) → music server + Get music (skippable)   ●
```

## 4. Nesting rules

These decide where a new feature goes. If a feature does not fit, change this file first.

1. **Source owns the place.** Anything browsed comes from a source (ABS, Navidrome, YouTube,
   fetch service, this device). It lives under that source's destination. Only Home, Search and
   Downloads mix sources, and they are read-only collections that link back to the owner.
2. **Things you play nest under what they belong to.** Episode under show, track under album,
   chapter under book. Never the other way round.
3. **Settings hold defaults, the player holds the moment.** A value that applies to everything
   (skip seconds, crossfade) is in Settings. A value for what is playing now (speed for this book,
   the sleep timer) is in the player. If something is both, the player shows the current value
   and the Settings entry is the default for new items.
4. **Connections are configured in one place.** Every server address, login and token is in
   Settings › Connections. A page that needs a missing connection shows an inline card built from
   the same component, so you can connect without leaving, and the card disappears once connected.
5. **One home, many doors.** A feature has exactly one home in the tree above. Other places may
   link to it (a door), but they never copy its controls. Example: trims live in the trim editor.
   The detail sheet shows "2 trims" as a door, not a second editor.
6. **Tabs for siblings, chips for filters, sheets for things.** Use LineTabs when switching shows
   a different set of things (libraries, Music sources). Use chips when it narrows the same set
   (browse mode, filters). Open a sheet when it is one thing.
7. **No feature only on one shell.** Everything in the tree exists on desktop and phone, except
   the system surfaces of each platform and the taskbar side setting. INPUT.md lists each
   feature's desktop and phone trigger.
8. **Planned features get their slot now.** The `○` items above already have a home, so building
   them never forces a layout change.

## 5. Navigation model

- **History**: L0 and L1 changes do not create history; L2, L3 and stations do. Back pops the
  newest. Switching destination clears the L2/L3 history of the one you left, but each
  destination remembers its own L1 view and scroll position.
- **Deep links**: every L2 has an address, `tympanicz://item/<id>`, `tympanicz://album/<id>`,
  `tympanicz://author/<id>` and so on. The address is used for "Go to…" links inside the app, for
  restoring the last view on start, and later for shared links and widgets.
- **Restore on start**: the app reopens the last destination and L1 view. It never reopens a
  sheet, dialog or station, except Now playing on a phone if the app was killed while it was open.
- **Cross-links**: author, narrator, series, album and artist names are links everywhere they
  are shown (law N5). A cross-link always opens the L2 in its owning destination.
