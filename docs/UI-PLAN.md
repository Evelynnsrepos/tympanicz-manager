# UI layout and design plan

Status: **proposal**, nothing here is built yet. It extends [design-language.md](design-language.md)
(Forest, the rice standard) rather than replacing it. Where this plan changes a rule there, the
change is called out and design-language.md gets updated in the same PR that builds it.

Inspiration: [shinkuan/x-shell](https://github.com/shinkuan/x-shell), a Quickshell (QML) desktop
shell for Hyprland. We borrow its ideas about space, motion and tokens. We do not copy its look
(paper/ink, mono labels, hazard stripes) or any of its code.

**The UI plan is five documents:**

| Document | What it answers |
|---|---|
| This file | The overall shape: layout system, desktop Stage, mobile, visual system, files, build order |
| [ui/MAP.md](ui/MAP.md) | Where every feature lives: the five levels, the full feature tree, nesting rules, navigation model |
| [ui/LAWS.md](ui/LAWS.md) | The design laws every screen follows, each with a check a reviewer can run |
| [ui/FLOWS.md](ui/FLOWS.md) | Every task step by step on desktop and phone, failure cases, tests, and a coverage table for every feature in FEATURES.md |
| [ui/INPUT.md](ui/INPUT.md) | Keys, mouse, gestures, what Back does, feedback channels, the five states of each screen, context menus |
| [ui/CHANNELS.md](ui/CHANNELS.md) | Audiobook and music: switching between them, playing both, per-channel volume, the Mixer, phone volume keys, lock screen, headphones, calls, sleep timer |

---

## 1. What we keep, what is wrong today

**Keep.** The Forest palette and the bubbly, rounded shapes. Tall condensed type (League Gothic
for titles, Sofia Sans Extra Condensed for everything else). The vertical spine taskbar with the
3 px glowing accent line. `LineTabs` for media kinds. The spinning disc, the wavy progress bar, the
frosted, see-through window. Themes as data.

**Problems seen in the current screens** (`design/screens/rice2`, `rice`, `docs/media/screens`):

| # | Where | Problem |
|---|---|---|
| P1 | Home, Library (desktop and phone) | Wave ribbons cut straight through shelf titles, cover captions and the grid. This breaks the "no noise" rule and makes text hard to read. |
| P2 | Desktop now playing | A floating modal over a dimmed library. Half its area is a wall of chip buttons (8 speeds, 7 sleep times), and the chapter list is clipped. |
| P3 | Phone now playing | Emoji transport icons (orange ⏮ ⏸), the system sans face instead of the theme fonts, and speed chips that run off the right edge. |
| P4 | Phone navigation | Eight text tabs in one scrolling row. "Downloads" is cut off, and everything sits at the top, out of thumb reach. |
| P5 | Library toolbar | The sort box and the "Downloaded" checkbox render as white, unthemed controls. Search, sort, filter chips, Play all and Shuffle all compete on one line. |
| P6 | Everywhere | No shared motion vocabulary. Each file picks its own durations (120, 160, 280 ms) and curves. |
| P7 | Pages | Each page builds its own header, so title size, margins and toolbar placement drift between pages. |

## 2. What we take from x-shell

| x-shell idea | How it shows up in x-shell | Tympanicz version |
|---|---|---|
| **One design-token singleton** (`config/Tokens.qml`) | Colors, type presets, motion curves and `ms()` scaled by `animation.scale` all live in one place. | Our `Theme` already holds colors and shape. Add **motion** and **type-role** tokens next to it (section 7), and route every duration through `Theme.ms()`. |
| **Spatial navigation, one camera** (`modules/deck/Deck.qml`) | The desktop shrinks into a live card, and stations (dashboard, player, settings) sit north, south, east and west of it. Shift+arrows move the camera. | **The Stage** (section 4). Opening Now Playing does not stack a modal. The library pulls back into a small card, and the player station takes the room. Search sits north of home and the reader east, as stations of their own. Queue and lyrics stay inside Now playing, so each has one home (MAP.md nesting rule 5). |
| **Decoration lives in the margins** (`StationBackdrop.qml`) | Rulers, registration marks and the station name outlined and cropped by the bottom edge. "Everything sits in the margins or below the content's contrast, so it never runs through text." | This fixes **P1**. Waves move into a *wave zone*: the band under the page header and the strip behind the player bar. Each station gets its name as a huge outlined title cropped by the bottom edge. This is our "station name" in League Gothic. |
| **Text-first rail with a sliding selection** (`modules/rail/RailRow.qml`) | Rows are text. The selection is a fill that slides in from the left "as in a game menu". Hovering a row opens its popout. | Keep our accent line, but give the taskbar **hover peeks**. Hovering Downloads shows a small popout with the active download and its progress. Hovering Music shows the last three albums. A click still navigates. |
| **Motion primitives as components** (`ui/Wipe`, `Grow`, `Roll`, `Decode`, `Flash`) | Small, named effects reused everywhere. All of them stop costing anything once settled. | A `qml/motion/` folder with `Wipe`, `Grow`, `Roll` (rolling digits for timers and the sleep countdown) and `Swap` (the line-change rise used for lyrics and track titles). No glyph-noise `Decode`; it does not fit the soft look. |
| **No overshoot** (`Tokens.ease`, `sweep`) | Standard curve in, emphasized acceleration out, plus a slow-fast-slow `sweep` for things crossing a whole area. | Adopt the same three curves. The design language already says "slow, continuous motion over bouncy springs". |
| **Segmented level** (`ui/Level.qml`) | A meter of N segments. Press or drag to pick, last segment in accent. | Replaces the speed and sleep chip walls (**P2**, **P3**). Speed becomes a segmented level from 0.5× to 3× with preset ticks. Sleep becomes a segmented level of minutes with an "end of chapter" pill beside it. |
| **Synced lyrics filled as sung** (`deck/Player.qml`, `wall/DeskLyrics.qml`) | The current line fills left to right. Clicking a line seeks there. An optional line sits on the wallpaper. | A lyrics station for music. For audiobooks the same view becomes the chapter list, with the current chapter filling as it plays. A "desk line" in the player bar shows the current lyric when the window is wide. |
| **Loaders only while shown** | Stations sit behind `Loader`s, so their timers and scans stop when hidden. | Every station and every heavy page (Stats, Get music, Reader) loads on demand and unloads when it has been off screen for a while. This saves battery on phones. |
| **Appearance presets** (`mode`, `accent`, `type`) | Three small switches on one settings page and in the launcher. | A **Quick look** row at the top of Settings → Theme: light/dark, five accent swatches, and two type presets (Tall: League Gothic and Sofia; Round: a rounded geometric face, if we bundle one). The full editor stays below. |
| **Hover model notes** (`docs/development.md`) | Use `HoverHandler` for hover and a plain `MouseArea` for clicks, because a hover-enabled `MouseArea` loses hover to a handler. | Write the same rule into AGENTS.md before the taskbar peeks are built. |

**What we leave out:** paper/ink monochrome, mono uppercase labels, hazard stripes, CJK
annotations, registration-mark rulers on every screen (too technical for the bubbly look; we use
the cropped outline title only), and the Hyprland-specific parts (layer shell, frame windows).

## 3. Layout system

### Window classes

| Class | Width | Shell | Navigation |
|---|---|---|---|
| Compact | < 600 | Mobile | Bottom dock + top LineTabs for the page's own sections |
| Medium | 600 to 1023 | Mobile (tablet, narrow window) | Slim taskbar (icons only, 56 px), no bottom dock |
| Expanded | 1024 to 1599 | Desktop | Spine taskbar (labels) |
| Wide | ≥ 1600 | Desktop | Spine taskbar + a docked right column (the Now playing panel: Up next or lyrics) |

A phone held sideways is medium with little height (`Ui.low`, under 500 px high). There the header is one line without the
wave, the mini player and the tiles are smaller, the slim taskbar shows the dock's five entries, sheets put their parts
side by side, and Now playing has the cover or text on the left and the controls on the right.

`Main.qml` decides today with `width < 760`. It becomes `App.windowClass`, computed once in QML
from width and platform. Pages read the class instead of measuring widths themselves.

### Grid and spacing

- 1 `spacing.unit` (10 px in Forest) is the gutter. Screen margin is 2 units on desktop and
  1.5 on phones.
- Cover grid: columns = `floor((contentWidth + gutter) / (tileMin + gutter))`, with
  `tileMin` = 180 px on desktop and 150 px on phones. That gives 3 columns on most phones,
  which closes the "fixed 3-column phone grid" item in design-language.md.
- Shelves (horizontal rows) use the same tile size as the grid so covers never change size
  between Home and Library.
- Touch targets are at least 44 px on every class. Desktop controls can be smaller to look at,
  but not to hit.

### Page anatomy (fixes P5 and P7)

Every page uses one `PageScaffold` component:

```
┌─────────────────────────────────────────────────────────────┐
│ TITLE (Heading 1)            LineTabs: AUDIOBOOKS MUSIC …   │  header
│ subtitle · muted, tracked                                   │
│ ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈ wave zone (decoration only) ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈ │
│ [ search ………………… ]  [sort ▾] [filter ▾]        ▶ Play  ⤮    │  toolbar (optional)
│ chips: All · Authors · Series · Narrators · Genres          │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│                 content (grid, shelves, list)               │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

- The header scrolls away with the content and leaves a **compact header** (title at
  Heading 2 size plus the tabs) pinned at the top, sliding in with `Wipe` from the top.
- The wave zone is a fixed band between header and toolbar. Waves never draw below it.
- Search, sort and filter are one row. On compact widths sort and filter fold into one
  "Sort & filter" sheet. The "Downloaded" checkbox becomes a chip in the filter row.

## 4. Desktop: the Stage

The Stage is the desktop shell's single root, replacing the page stack plus modal overlays.
It has a **home position** and **stations**, and one camera moves between them.

```
                    ┌───────────────┐
                    │   SEARCH      │  north: full-screen search across all media
                    └───────┬───────┘
              ┌─────────────┴──────────────┐  ┌──────────────┐
              │        HOME POSITION        │──│ READER       │
              │   taskbar + current page    │  │ east, only   │
              └─────────────┬──────────────┘  │ while a book │
                    ┌───────┴───────┐          │ is open      │
                    │  NOW PLAYING  │          └──────────────┘
                    └───────────────┘  south: the player station (queue, chapters, lyrics inside)
```

- **What moves**: only the page area. The taskbar stays put. The player bar hides in the south
  station (Now playing has its own controls) and stays everywhere else.
- **Entering a station**: the page shrinks into a card (radiusLarge, glow at 0.3) that parks
  in the corner away from the station, at one fifth of the window. Clicking the card or pressing
  Esc returns. This is x-shell's camera, in bubbles. Duration `motion.long` with `sweep`.
  The card is a still snapshot of the page (`layer` with `live: false`), not a live render, so
  the station costs no extra GPU time while it is open.
- **Keyboard**: Ctrl+arrow moves the camera one step in that direction (Ctrl means Cmd on
  macOS, as Qt maps it). Ctrl+F jumps north. Esc steps back.
- **Small screens / reduced motion**: the camera becomes a cross-fade of `motion.short`.

### Home position

```
┌────┬───────────────────────────────────────────────────────────┐
│ T  │ PAGE (PageScaffold)                                        │
│ Y  │                                                            │
│ M  │                                                            │
│ P  │                                                            │
│ ·  │                                                            │
│ H  │                                                            │
│ O  │                                                            │
│ M  ├────────────────────────────────────────────────────────────┤
│ E  │ (●) TITLE · chapter   ⤮ ⏮ ↺ (▶) ↻ ⏭ ⟲   ~~~~●──── 1.0× ☾ ⤢ │ player bar
└────┴────────────────────────────────────────────────────────────┘
```

- **Taskbar**: unchanged look. Adds hover peeks (section 2) and a tiny "now playing" dot on
  the entry whose media is playing. Entries: a search icon, then Home, Library, Music, Downloads,
  Stats, then a gap, Settings and the account ring. Playlists, YouTube and Get music move into
  Library and Music (MAP.md §2), so the bar stays short enough for 768 px tall screens.
  Spine labels are as tall as their text, so the bar is checked at a 700 px window: when the
  entries do not fit, the wordmark hides first, then labels shrink to `font.size` × 0.8, then the
  bar switches to icons with tooltips (the Medium layout's slim bar).
- **Player bar**: the wave zone's second home. Waves sit behind the bar only. At Wide, the
  current lyric or chapter title runs in the middle as the "desk line" (`Swap` on change).
  The expand button and a click on the cover open the south station.
- **Wide class**: a docked right column (320 px) shows the Now playing panel (Up next, chapters
  or lyrics), the same component as in the station. It is a door, not a second home.

### South station: Now playing (fixes P2)

```
┌───────────────────────────────────────────────────────────────┐
│                                         ┌──────┐               │
│  ┌──────────────────┐   CHAPTERS · BOOKMARKS · QUEUE · TRIMS   │
│  │                  │   ───────────────────────────────────   │
│  │   COVER (glow)   │   ▍Chapter 2            12:34 / 32:30   │  current one fills as it plays
│  │                  │    Chapter 3                    32:30   │
│  └──────────────────┘    Chapter 4                    32:30   │
│  A FIELD GUIDE TO FOG                                          │
│  Tobin Rask · Chapter 2                                        │
│  ~~~~~~~~~~●──────────────── 12:34  −19:55                     │
│       ⏮   ↺   ( ▶ )   ↻   ⏭                                    │
│  SPEED  ▮▮▮▮▯▯▯▯▯▯▯▯▯▯ 1.00×   SLEEP ▮▮▯▯▯▯ 15 min  [end of ch.] │
│  VOLUME ▮▮▮▮▮▮▮▮▮▮▮▮▯▯                                         │
│                                   ┌───────┐                    │
│ NOW PLAYING (huge outline, cropped│ page  │ by bottom edge)    │
└───────────────────────────────────┴───────┴────────────────────┘
```

- Left column: cover, title, author and chapter, wavy seek, transport. Right column: the tab
  list (LineTabs, not filled pills) with chapters, bookmarks, queue, trims and lyrics.
- Speed, sleep and volume are `Level` meters. The sleep timer value uses `Roll` so the minutes
  tick down visibly. "+ Bookmark" becomes an icon button beside the seek bar.
- The library card parks in the top-right corner.
- For **music** the right column defaults to lyrics (current line filled as sung, click to
  seek). For **podcasts** it defaults to show notes. For **audiobooks** it defaults to chapters.

### Other desktop surfaces

- **Item details** (book, album, show): stays a dialog, but slides up from the bottom as a
  sheet with a large cover header, rather than a centered modal.
- **Reader** (ebooks): the reader is its own station (east of home, only while a book is open). Like the
  south station it hides the player bar; read-aloud shows its controls in the reader's own bar. The
  page uses the theme's `surface` and `text` colors. Waves and glow are off inside it.
- **Settings**: a two-column page. The left side is a list of sections (Account & data,
  Connections, Playback, Downloads, Appearance, About; MAP.md has what is in each) using the same accent line as the taskbar. The
  right side is the section. Appearance starts with the Quick look row.
- **Toasts and banners**: the banner stays a pill at the top centre of the page area,
  sliding in with `Wipe`; toasts rise above the player bar (INPUT.md §5). Errors use `accentAlt` for the dot only, never for text.

## 5. Mobile

### Compact (phones)

```
┌─────────────────────────┐
│ ▍AUDIOBOOKS  MUSIC  POD │  page tabs (LineTabs, scroll if needed)
│ GOOD MORNING            │  header, scrolls away
│ EVELYNN · WED 2 DEC     │
│ ≈≈≈≈≈≈ wave zone ≈≈≈≈≈≈ │
│ ┌────┐ ┌────┐ ┌────┐    │
│ │    │ │    │ │    │    │  3-column grid / shelves
│ └────┘ └────┘ └────┘    │
│                         │
│ (◉ disc) Title   ⏮ ▶ ⏭  │  floating mini player (pill)
│  ⌂     ▦     ♪     ⌕   ≡ │  bottom dock
└─────────────────────────┘
```

- **Bottom dock** (fixes P4): five icons with tall labels under them. Home, Library, Music,
  Search, More. The current one has the accent line *above* it (horizontal version of the
  spine line). More opens a sheet with Downloads, Stats, Settings, and the
  account in its header. Podcasts and ebooks are Library tabs (MAP.md §2).
- **Top LineTabs stay**, but only for the current page's own sections (for example Library: one tab per
  Audiobookshelf library, such as Audiobooks, Podcasts, Ebooks). This keeps the signature look without eight tabs.
- **Mini player**: the disc pill floats 1 unit above the dock. Swipe left/right skips, swipe
  up opens Now playing, long press opens the Mixer (CHANNELS.md).
- **Audiobook and music together**: when both channels are loaded the pill becomes a two-row
  card, with the focused channel on top and the other one below, each with its own play/pause.
  Tapping the lower title swaps them. Switching versus playing both, both volumes and the phone
  volume buttons are designed in [ui/CHANNELS.md](ui/CHANNELS.md).
- **Wave zone**: under the header, as on desktop, and once more behind the dock. Never under
  the grid.

### Phone now playing (fixes P3)

- A full-screen sheet that grows out of the mini player (the disc morphs into the cover).
  Swipe down to close.
- Order, top to bottom: grab handle, cover with glow, title and author in the theme fonts,
  chapter in accent, wavy seek, transport with Lucide icons on the accent circle.
- Below the fold: one row of four round buttons (speed, sleep, mix, more). Each opens a small
  bottom sheet: speed and sleep with their `Level`, mix with the Mixer (both channels' volumes,
  CHANNELS.md §3). No chip walls.
- The handle row at the bottom ("Up next · Chapters · Lyrics") opens the lists as a second
  sheet with LineTabs. It is tapped or swiped on the handle, never from the screen's bottom edge.
- With two channels loaded, channel tabs (SPEECH · MUSIC) sit at the top and the cover swipes
  between the two channels' pages (CHANNELS.md §3).
- Station names (the outlined, cropped title) appear here too, at 60 % size.

### Medium (tablets, narrow desktop windows)

- Slim taskbar on the left (icons with a tooltip, accent line), no bottom dock.
- Now playing is the desktop south station without the parked card (no room); it slides up.
- Grid uses the same column formula, usually 4 to 6 columns.

### Platform notes

- Android/iOS: respect safe areas (notch, gesture bar). The dock sits above the gesture bar,
  and waves extend under it.
- Android: the back gesture steps back through stations and sheets, like Esc (Qt delivers it as
  `Key_Back`). Pages are retraced one by one (`BackTrail`). On the first one it sends the app to the background (`moveTaskToBack`) instead of
  finishing the activity, which would quit Qt and stop playback. Horizontal swipes start at least
  24 px from the screen edges so they do not fight the system back gesture.
- Phones get `windowOpacity` 1 (no see-through window on mobile), but surfaces can still be
  translucent over a background image.

## 6. Screens per media kind

| Media | Library view | Details | Now playing right side | Special |
|---|---|---|---|---|
| Audiobooks | Grid with progress pill on the cover; series stack badge | Chapters, narrators, series order | Chapters | Sleep, bookmarks, trims |
| Music | Albums grid, Artists (round covers), Playlists, Songs list | Album: track list with disc numbers | Lyrics, then queue | Shuffle/repeat, crossfade, Get music tab |
| Podcasts | Shows grid with a pink `accentAlt` "new" dot | Episode list with played state | Show notes | Auto-download, mark played |
| Ebooks | Grid with a reading-progress ring | Description, TOC | (reader station instead) | Read aloud uses the audio player bar |

Home shows mixed shelves: Continue (all kinds), Suggested, Recently added, and one shelf per
media kind the user actually has.

## 7. Visual system changes

### New theme tokens (to add to ARCHITECTURE.md before building)

```
motion:  scale (0.25..2), reduce (bool), short (120), medium (240), long (420)
         // curves are fixed in code: ease, easeIn, sweep (x-shell's three)
decor:   waveZone (header|bar|both|off), stationTitles (bool), peeks (bool)
type:    preset (tall|round)          // picks font.family and font.display defaults
```

`Theme.ms(v)` returns `v × motion.scale`. `motion.reduce` is separate on purpose: a scale of 0
would make fades instant too. With `reduce` on, the motion primitives and the camera switch to a
`short` fade, and the disc stops. Qt (6.10) reports contrast preference through
`QAccessibilityHints` but has no reduced-motion hint, so `ThemeEngine` reads the platform
setting where it is cheap (GNOME `enable-animations`, Windows client-area animation, macOS
reduce motion, Android animator scale 0) and the Settings switch always overrides it.

### Type roles

Extend `Heading` levels with two more roles: **Station** (display face, 9 × `font.size`,
outline only, 6 % opacity, cropped by the bottom edge) and **Readout** (family face, tabular
figures, for times and the sleep countdown, used by `Roll`).

### Controls (fixes P5)

Every control comes from `qml/components/T*.qml`. `TComboBox` and `TCheckBox` already exist but
the Library page does not use them; the plan is to replace all stock controls and add a
`scripts/check-rules.sh` grep that fails on `ComboBox {` / `CheckBox {` outside components.

## 8. Motion spec (fixes P6)

| Event | Primitive | Duration | Curve |
|---|---|---|---|
| Press on tile | scale 1.03 | short | ease |
| Taskbar line moves | translate | medium | ease |
| Compact header appears | `Wipe` down | short | ease |
| Station change | camera (scale + translate) | long | sweep |
| Sheet open / close | translate | medium | ease / easeIn |
| Track or chapter title changes | `Swap` (old rises out, new rises in) | medium | ease |
| Sleep timer / clock digits | `Roll` | medium | ease |
| Lyric line fill | linear with position | follows playback | linear |
| Hover peek | `Grow` from the taskbar edge, then fade content | short | ease |
| Disc | rotation, one turn per 9 s | continuous | linear |

Rules: nothing overshoots; nothing animates while hidden (stop on `visible: false`); waves stay
static; every duration goes through `Theme.ms()`.

## 9. Module and file plan

New and changed QML, each well under 600 lines. Line counts are estimates.

```
qml/
  Main.qml                    window classes (App.windowClass), picks shell          ~80
  motion/                     NEW: motion primitives, no app state
    Wipe.qml                  reveal / erase behind a travelling edge                ~70
    Grow.qml                  line growing from one end                              ~40
    Roll.qml                  per-digit rolling readout                              ~80
    Swap.qml                  two-copy text swap with a short rise                   ~70
  components/
    PageScaffold.qml          NEW: header, wave zone, toolbar, compact header        ~150
    StationTitle.qml          NEW: huge outlined name cropped by the bottom edge     ~40
    Level.qml                 NEW: segmented meter (speed, sleep, volume)            ~120
    Peek.qml                  NEW: hover popout frame anchored to the taskbar        ~80
    ItemRow.qml               NEW: the one list row for any item (law S5)            ~90
    ContextMenu.qml           NEW: right-click / long-press menu from ItemActions    ~90
    DetailSheet.qml           NEW: L2 sheet frame with in-place back history         ~140
    TaskSheet.qml             NEW: L3 dialog (desktop) / bottom sheet (phone)        ~100
    ConnectCard.qml           NEW: server card, used in Settings and inline          ~150
    Toast.qml, Banner.qml     NEW: the two message pills (INPUT.md §5)            ~70 each
    StateView.qml             NEW: loading / empty / offline / not connected         ~110
    TSwitch.qml               NEW: themed switch                                     ~40
    WaveBackdrop.qml          CHANGED: draws only inside a given zone rect           ~60
  desktop/
    Stage.qml                 NEW: camera, stations, keyboard; replaces the stack    ~250
    StationCard.qml           NEW: the parked page card                              ~60
    DesktopShell.qml          CHANGED: taskbar + Stage + player bar                  ~90
    Taskbar.qml               CHANGED: peeks, playing dot                            ~200
    PlayerBar.qml             CHANGED: desk line, wave zone                          ~150
    NowPlayingStation.qml     NEW: replaces NowPlaying.qml                           ~220
    NowPlayingPanel.qml       NEW: Up next / chapters / bookmarks / lyrics tabs, also
                              the Wide docked column and the phone lists sheet        ~200
    LyricsView.qml            NEW: synced lines with fill, tap to seek               ~160
    SearchStation.qml         NEW                                                    ~150
    ReaderStation.qml         CHANGED: ReaderView as a station                       ~150
  mobile/
    MobileShell.qml           CHANGED: dock, page tabs, sheets                       ~120
    BottomDock.qml            NEW                                                    ~90
    MoreSheet.qml             NEW                                                    ~80
    NowPlayingSheet.qml       NEW: replaces compact NowPlaying                       ~220
    ListsSheet.qml            NEW: sheet frame around NowPlayingPanel               ~60
  pages/                      each page moves onto PageScaffold
    details/                  NEW: BookDetail, ShowDetail, AlbumDetail, ArtistDetail,
                              GroupDetail (author/series/narrator/genre/collection),
                              PlaylistDetail                                   ~120-200 each
    settings/                 NEW: one file per Settings section (SettingsPage becomes the
                              two-column frame): AccountSection, ConnectionsSection,
                              PlaybackSection, DownloadsSection, AppearanceSection, AboutSection
```

C++ side: no new module. `ThemeEngine` gains the motion, decor and type tokens.
`app` gains `ItemActions` (which actions an item supports, law A1: that is business logic,
so it is C++; it sits in `app` because it needs `abs`, `sources` and `downloads` together) and
a small `DeepLink` parser for `tympanicz://` addresses, with a unit test.
Navigation history (MAP.md §5) is UI state, so by AGENTS.md rule 5 it stays in QML: a `Nav`
singleton in `qml/` holds the history stack and each destination's view and scroll. Only the
last place is saved, through `App` into QSettings, so it survives a restart. Lyrics fill needs the current
line's start and end: `Lyrics` already exposes line start times (`lines`, `lineAt`), and the
end is the next line's start (or the track end for the last line).

AGENTS.md gets: the `qml/motion/` folder, the `HoverHandler` rule, and "every duration through
`Theme.ms()`". ARCHITECTURE.md's QML table gets `qml/motion/`, `qml/pages/details/` and
`qml/pages/settings/`, and its module table gets `ItemActions` and `DeepLink` under `app`, in
the same PR that adds them (AGENTS.md rule 4).

## 10. Build order

Each step is one PR that leaves the app working.

1. **Tokens and motion**: motion/decor/type tokens in ThemeEngine and ARCHITECTURE.md;
   `qml/motion/` primitives; move existing durations onto `Theme.ms()`.
2. **Page scaffold and wave zone**: `PageScaffold`, zone-limited `WaveBackdrop`, move Home and
   Library onto it, themed toolbar controls (P1, P5, P7).
3. **Level and the phone player**: `Level`, `NowPlayingSheet`, Lucide icons and theme fonts on
   mobile (P3).
4. **Mobile navigation**: `BottomDock`, `MoreSheet`, page tabs, column formula (P4; closes the
   3-column grid item).
5. **Desktop Stage**: `Stage`, `StationCard`, `NowPlayingStation` (P2), keyboard navigation.
6. **Panel and search**: `NowPlayingPanel` with lyric line fill, search station, Wide docked column.
7. **Taskbar peeks and desk line**.
8. **Settings layout and Quick look**; per-media details sheets; reader station.
9. **Two channels** (CHANNELS.md §9): focus, listening mode and two queues in `ChannelMixer`
   and `AppContext`; the two-row mini player, channel tabs and `MixerPanel`. Can come right
   after step 3, since the phone player is built there.
10. **Navigation model and actions**: `Nav`, `DeepLink`, `ItemActions`, `ContextMenu`, `StateView`,
   Toast and Banner; every page draws its five states (law FB1). This can move ahead of step 5 if
   the Stage needs it.
11. **Flow tests**: extend `--ui-test` to walk the tests listed in FLOWS.md. Built: `--ui-walk` (`qml/UiWalk.qml`)
   walks the server-free parts; flows that need a server (F2 resume, F5 reorder, F7 trims, F8
   network loss) stay manual until CI has a test server.

Every step re-checks the coverage table in FLOWS.md: a feature that loses its trigger on
either shell blocks the PR.

Screenshots for each step come from the existing `scripts/promo/scenes-forest.sh`, run once per
PR, not per commit.

## 11. Open questions

1. Bottom dock on phones: is it fine to move primary navigation to the bottom, keeping the tall
   tabs on top only for in-page sections?
2. Should "Round" type preset exist? It means bundling a second pair of fonts.
3. Wave zone default: `both` (header and player bar), or header only?
4. Playlists: the plan splits them by source (Audiobookshelf playlists in Library, music
   playlists in Music). Is that fine, or do you want one Playlists place that shows both?
5. Phone dock: is Search worth a dock slot, or should Downloads take it (better offline)?
