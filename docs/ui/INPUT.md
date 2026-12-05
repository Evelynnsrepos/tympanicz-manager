# Input, feedback and screen states

Part of the [UI plan](../UI-PLAN.md). This file covers every key, click and gesture, what Back does
on each level, how the app reports things, and which states each screen has to draw. Laws are in
[LAWS.md](LAWS.md), places are in [MAP.md](MAP.md), and tasks are in [FLOWS.md](FLOWS.md).

---

## 1. Keyboard (desktop)

Single-key shortcuts never fire while a text field has focus (Space types a space there).
Every shortcut has a visible button or menu equivalent (law N6). Settings › About lists them,
and `?` opens the list as an overlay.

| Key | Action | Visible equivalent |
|---|---|---|
| Space | Play / pause | Play button |
| ← / → | Skip back / forward by the Settings amounts | ↺ ↻ buttons |
| Shift+← / Shift+→ | Previous / next chapter or track | ⏮ ⏭ |
| + / − | Speed up / down one preset | Speed level |
| M | Mute primary channel | Volume level |
| B | Add bookmark | + Bookmark |
| S | Cycle sleep timer: off → 15 → 30 → 60 → end of chapter → off | Sleep level |
| Q | Up next panel | Up next tab |
| L | Lyrics / chapters panel | Lyrics tab |
| Ctrl+↓ / Ctrl+↑ | Open / close Now playing (south station) | Expand button |
| Ctrl+← / Ctrl+→ | West (Up next) / east (Lyrics, Reader) station | Panel tabs |
| Ctrl+F | Search station | Taskbar search icon |
| Ctrl+1 … Ctrl+5 | Home, Library, Music, Downloads, Stats | Taskbar |
| Ctrl+, | Settings | Taskbar |
| Esc | Back one level (section 3) | Back arrow / close |
| Tab / Shift+Tab | Move focus | – |
| Enter | Activate focused item (tiles: open detail) | Click |
| Shift+Enter | On a tile or result: play | Cover play button |
| Delete | Remove the focused queue / playlist row (Undo) | Row `⋯` › Remove |
| Menu key / Shift+F10 | Context menu of the focused item | Right-click, `⋯` |
| F11 | Full-screen window | Window controls |
| ? | Shortcut overlay | Settings › About |

In the Reader: ← / → change page or chapter, + / − change font size, Space starts or pauses
read-aloud.

## 2. Mouse and focus (desktop)

- **Click** a tile opens its detail; the round play button on the cover (shown on hover) plays.
- **Double-click** a row in a list plays it.
- **Right-click** anything playable opens the context menu (law A3). Right-click on the taskbar
  opens: Dock left, Dock right, Appearance….
- **Hover** shows tooltips after 600 ms and taskbar peeks after 300 ms. Peeks close 200 ms after
  the pointer leaves both the entry and the peek.
- **Mouse back / forward buttons** mean Back / nothing (no forward history).
- **Scroll** on the volume or speed level changes it by one step.
- **Drag** rows by their handle in Up next and playlists. Dropping a cover from a file manager on
  the theme editor sets it as the background image ◆.
- **Focus ring**: the accent line on navigation, a 2 px accent outline (radius-matched) on
  everything else. It is shown only after keyboard use, like `:focus-visible`.
- **Hover implementation rule (from x-shell):** use `HoverHandler` for hover state and a plain
  `MouseArea` without `hoverEnabled` for clicks. A hover-enabled `MouseArea` under a
  `HoverHandler` loses hover in Qt 6.

## 3. Back on every level

| You are in | Back (Esc, ⟵ gesture, mouse back, swipe down on a sheet) does |
|---|---|
| L3 task with unsaved typing (playlist name, theme name, paste box) | Asks "Discard?" once (N2) |
| L3 task | Closes it, returns to its L2 or station |
| Trim edit mode | Leaves edit mode (trims are already saved) |
| L2 detail opened from another L2 | Returns to the previous L2 |
| L2 detail | Closes the sheet, returns to the view at the same scroll position |
| Station | Returns to the level it was opened from |
| Search station with text | First Back clears the text, second closes |
| L1 view other than the first | Goes to L0 Home (no history between views) |
| L0 Home, desktop | Nothing |
| L0 Home, Android | Leaves the app; playback keeps going |
| Reader | Closes the reader, position saved |
| First run step 2+ | Previous step |

## 4. Touch gestures (phone)

Every gesture has a button for the same action (N6).

| Where | Gesture | Action | Button |
|---|---|---|---|
| Mini player | Tap | Open Now playing | – |
| Mini player | Swipe up | Open Now playing | – |
| Mini player | Swipe left / right | Next / previous | ⏭ ⏮ |
| Mini player | Long-press | Up next sheet | Now playing › Up next |
| Now playing | Swipe down | Close | Collapse arrow |
| Now playing | Swipe up from bottom | Lists sheet | Handle row |
| Now playing cover | Double-tap left / right half | Skip back / forward | ↺ ↻ |
| Any tile or row | Long-press | Context menu (A3) | `⋯` |
| Queue / playlist row | Swipe left | Remove (Undo) | Row `⋯` › Remove |
| Queue / playlist row | Long-press, then drag | Reorder | – (desktop drag) |
| Any sheet | Swipe down | Close | ✕ / Back |
| Lists, grids | Pull down at top | Refresh from server | `⋯` › Refresh |
| Reader | Tap middle | Show / hide bars | – |
| Reader | Tap left / right edge | Previous / next page | ‹ › |
| Lyrics | Tap a line | Seek to it | – |
| Phone | Shake (while the sleep timer runs) ○ | +5 min | +5 min pill |

## 5. Feedback channels

There are exactly four ways the app speaks. Each message uses the lowest one that fits.

| Channel | Use | Looks | Lasts |
|---|---|---|---|
| **In place** (law A6) | Result of a press: Download → ring, Add to queue → count flash | The control itself changes | Until the state changes |
| **Toast** | Confirmation with Undo, or a result shown somewhere else ("Added to Road trip · Open") | Pill above the player bar, `surfaceAlt`, one action max | 6 s, or until Undo |
| **Banner** | One global condition: offline, a server needs sign-in, N changes to sync | Pill under the player bar's top edge (one at a time, most important wins) | While true |
| **Dialog** | Only the permanent losses in law A4 | L3 dialog, destructive button outline-muted | Until answered |

Banner priority, highest first: a server needs sign-in, offline, syncing N changes, back online.

## 6. Screen states

Each list or grid screen draws all five (law F1). "Card" means the inline connect card built from
the Settings component (MAP.md nesting rule 4).

| Screen | Loading | Empty | Offline | Not connected / error |
|---|---|---|---|---|
| Home | Skeleton shelves | "Connect a server" card with buttons for ABS and music | On this device shelf first, other shelves hidden | Shelf from cache, banner |
| Library grid | Skeleton tiles | "Nothing in this library yet" | Downloaded items only, subtitle "Offline" | ABS card |
| Library filter result | – | "No books match" · Clear filters | same | – |
| Item detail | Cover from cache + skeleton text | – | Download-only actions; "Not downloaded" note | Retry inline |
| Music › My music | Skeleton tiles | "Your music server has no albums yet" · Get music | Downloaded songs only | Music server card |
| Music › YouTube | Skeleton rows | "Search for a song, artist or album" | "YouTube needs a connection" | Invidious card |
| Music › Get music | Skeleton rows | "Paste a link to start" | "Get music needs a connection" | Fetch token card |
| Search | Group skeletons | Recent searches, or "No results for …" | Only On this device answers | Per-group "Couldn't reach …" |
| Downloads | – | "Nothing downloaded yet. Open a book and press Download." | Same (it is the offline home) | – |
| Stats | Skeleton numbers | "Listen to something to start your stats" | "Stats need a connection to your server" | Retry |
| Now playing | Cover from cache, "Loading…" in the title row | – (only opens when loaded) | Plays local file | "Can't play this item" + Retry, Skip |
| Lyrics | Skeleton lines | "No lyrics found" | "Lyrics need a connection" (cached ones still show) | – |
| Reader | Chapter skeleton | – | Downloaded books only | "Couldn't open this book" + Retry |
| Settings › Connections | Status dot pulses | – | Cards show "Offline", fields stay editable | Error under the field |

## 7. Context menu contents

Built from one `ItemActions` model (law A1). Order is fixed; entries an item cannot do are left out.

| Entry | Books | Podcast episode | Album / track | YouTube result | Playlist |
|---|---|---|---|---|---|
| Play | ✓ | ✓ | ✓ | ✓ | ✓ |
| Play next | ✓ | ✓ | ✓ | ✓ | ✓ |
| Add to queue | ✓ | ✓ | ✓ | ✓ | ✓ |
| Add to playlist… | ✓ (ABS) | ✓ (ABS) | ✓ (music) | – | – |
| Read | ebooks | – | – | – | – |
| Download / Remove download | ✓ | ✓ | ✓ | – | music only |
| Mark finished / played ○ | ✓ | ✓ | – | – | – |
| Edit trims | ✓ | ✓ | ✓ | – | – |
| Go to author / show / artist / album | ✓ | ✓ | ✓ | – | – |
| Details | ✓ | ✓ | ✓ | – | ✓ |
| Delete playlist | – | – | – | – | ✓ (asks first) |
