# Two channels: switching and listening to both

Part of the [UI plan](../UI-PLAN.md). This covers how the app behaves when someone goes back and
forth between an audiobook and music, or listens to both at once, on phones first and then on
desktop. It replaces the short flow F6 in [FLOWS.md](FLOWS.md), which now points here.

Status: built on `unstable` (UI plan step 9), except: the notification's "Mixer" action and the fade in after
an interruption (§6; the Android media service itself is built), phone volume buttons in the Mixer (§3), the Mixer as a popover and in
the Wide column (§4, comes with steps 5–7), "Always do this" in the toast, and the desktop and iOS system
events in §6. Section 1 describes the code before this work.

---

## 1. What exists today

- `ChannelMixer` (`src/player/ChannelMixer.h`) owns two `PlayerEngine`s, called *main* and *side*.
  Each item is routed by kind: **spoken** (audiobooks, podcasts, read-aloud) or **music**
  (Navidrome `nd:`, YouTube `yt:`, ABS music). An engine that already holds a kind keeps it, so
  there is never more than one spoken item and one music item loaded.
- Starting music while a book plays keeps the book playing. Both play, and music ducks to
  `duckLevel` (default 30 %) while speech plays. Read-aloud counts as speech.
- Each kind remembers its own volume.
- The QML `Player` is always the *main* engine. The player bar, MPRIS, the tray, the cover accent
  and the keyboard shortcuts follow it. The *side* engine appears as `SideChannel`, a strip
  with its cover, title, a volume slider, skip back, play/pause and close.
- There is **one** `PlaybackQueue`, which drives whichever engine last started from it.

**Gaps this plan closes:**

| # | Gap | Effect today |
|---|---|---|
| G1 | Main/side are fixed engines, not "the one I'm looking at" | You can't bring the side channel to the front. Media keys always hit whatever loaded first. |
| G2 | No choice between switching and listening to both | Starting music always plays it alongside the book. Someone who wants to switch must pause the book by hand. |
| G3 | One shared queue | Queueing an album, then starting a book, then queueing a chapter mixes both kinds in one list. |
| G4 | Phone has no room for the side strip | Strip + mini player + navigation take a third of the screen. |
| G5 | Volume is two sliders in two places | No single place to balance book against music, and phone volume keys move both. |
| G6 | Sleep timer, lock screen, headphones and calls only know the main engine | Unplugging headphones or a phone call can leave the other channel playing. |

## 2. The model

### Two channels, named by what they play

The UI never says "main" or "side". The two channels are **Speech** and **Music**, with the
icon of their kind (book / podcast / reader for Speech, a note for Music). This matches how the
mixer already routes, and it means a channel never changes its meaning under you.

Each channel has its own:

| Per channel | Notes |
|---|---|
| Item and position | Speech syncs progress to Audiobookshelf; Music scrobbles (unchanged) |
| **Queue** (fixes G3) | "Play next" and "Add to queue" go to the queue of the item's kind |
| Play / pause state | Independent |
| Volume | Saved per channel (unchanged) |
| Speed | Speech: per book (unchanged). Music: 1× unless changed, not saved per song |
| Sleep timer target | See section 7 |

### Focus: the channel in front

Exactly one loaded channel has **focus**. The focused channel is the one that:

- fills the player bar (desktop) and the big row of the mini player (phone);
- gets the media keys, headset buttons, lock screen, notification, MPRIS and the tray;
- gets the keyboard shortcuts (Space, arrows, + / −, B);
- gives its cover's accent color to the theme, when "accent from cover" is on.

Focus rules:
1. Starting something gives its channel focus.
2. Tapping the other channel's title (anywhere it is shown) moves focus there. This is a
   **swap**, and it never changes what is playing.
3. If the focused channel is unloaded (closed, or its queue ends), focus moves to the other.
4. Focus is remembered across restarts with both channels' items.

### Listening mode: one at a time, or both

A setting with a quick toggle (fixes G2):

| Mode | Starting something on the other channel | Pressing play on the paused channel |
|---|---|---|
| **One at a time** (default) | Pauses the channel that was playing, keeps its place | Pauses the other one again |
| **Both together** | Leaves the other channel playing; music ducks under speech | Plays it alongside |

- The first time the other channel starts in a session, a toast says what happened and offers
  the other mode:
  *"Music started. Your book is paused at 1:12:40. [Play both]"* or, in Both mode,
  *"Playing with your book. [Pause the book]"*. Pressing the action does it now and asks
  nothing more. "Always do this" in the toast's `⋯` sets the mode.
- The mode lives in three places that all show the same value: the Mixer sheet (section 4),
  Settings › Playback › Two channels, and the toast.
- Starting something of the **same** kind replaces that channel's item (one book at a time),
  with a toast: *"Replaced The Quiet Orbit (saved at 2:03:11). [Undo]"*. Two books at once is
  out of scope on purpose.

## 3. Phone

### Mini player, one channel

Unchanged from the UI plan: the disc pill above the dock.

### Mini player, two channels (fixes G4)

When both channels are loaded, the pill grows into **one card with two rows**, instead of a
second strip:

```
┌────────────────────────────────────────┐
│ (◉) THE QUIET ORBIT        ↺  (❚❚)      │  focused channel: disc, title, chapter, skip back, play/pause
│     Chapter 4 · 1:12:40                  │
│ ─────────────────────────────────────── │
│ ♪ Harbor Lights · Mara V.  ▮▮▮▯  (▶)    │  other channel: kind icon, title, small volume meter, play/pause
└────────────────────────────────────────┘
 ⌂ HOME   ▦ LIBRARY   ♪ MUSIC   ⌕   ≡
```

- Height: 64 px for one row, 104 px for two. With the dock that is 168 px plus the safe
  area, about 24 % of an 800 px phone, inside law S4's 30 %.
- **Both rows have their own play/pause**, so either channel is one tap away.
- Tapping the second row's title **swaps focus**. The rows trade places with a short
  vertical slide (M2), and the disc moves with its channel.
- The small meter in the second row shows that channel's volume. While it is ducked, the ducked
  part is drawn lighter. Tapping the meter opens the Mixer sheet.
- Tapping the first row, or swiping up on the card, opens Now playing on the focused channel.
- Long-press anywhere on the card opens the Mixer sheet.
- Swiping the first row left or right skips in the focused channel (24 px clear of the edges).
- To close a channel, swipe its row down, or use `⋯` › Stop in Now playing. An Undo toast
  follows (law A4).

### Now playing, two channels

```
┌─────────────────────────┐
│ ⌄    ▍SPEECH ●   MUSIC ● │  channel tabs: the line marks the one shown, ● = playing
│                         │
│   ┌─────────────────┐   │
│   │   COVER (glow)   │   │  swipe left/right on the cover: show the other channel
│   └─────────────────┘   │
│   THE QUIET ORBIT       │
│   Mara Velde · Ch. 4    │
│   ~~~~~~●──────────     │
│     ⏮  ↺  (❚❚)  ↻  ⏭    │
│  (speed) (sleep) (mix) (⋯) │  round buttons; mix opens the Mixer sheet
│ ── Up next · Chapters ──│  handle row → lists sheet for this channel
└─────────────────────────┘
```

- The screen shows one channel at a time, as two pages. The **channel tabs** at the top
  (LineTabs, the design's signature) switch pages, and so does a horizontal swipe on the cover.
  The page shown is the focused channel, so switching pages is a swap (rule 2).
- With one channel loaded, the tabs are hidden and the screen is exactly the one-channel design.
- The lists sheet (Up next, Chapters, Bookmarks, Lyrics) shows the current page's channel. Its
  queue is that channel's own queue.
- The **mix** button replaces the volume level on phones, because volume is per channel and
  needs both channels side by side.

### The Mixer sheet (fixes G5)

One bottom sheet controls everything about the two channels. It opens from: the mix button in
Now playing, a long-press on the mini player card, the meter in its second row, and the
notification's "Mixer" action (section 6).

```
┌─────────────────────────┐
│ ─── (grab handle)       │
│ MIXER                   │
│                         │
│ 📖 SPEECH   The Quiet Orbit        (❚❚) │
│ ▮▮▮▮▮▮▮▮▮▮▮▮▮▯▯▯▯▯▯▯  65 %              │  Level, full width, drag or tap
│                         │
│ ♪ MUSIC    Harbor Lights           (▶)  │
│ ▮▮▮▮▮▮▮▯▯▯▯▯▯▯▯▯▯▯▯▯  35 % · ducked to 30 % while speech plays │
│                         │
│ Listening   ( One at a time | Both together )   │  segmented switch
│ Lower music under speech   [on]   to 30 %       │  duck switch + level
│                         │
│ [ Pause both ]          │  or "Play both" when both are paused
└─────────────────────────┘
```

- Each channel row: kind icon, channel name, title (tap = swap focus and close the sheet),
  play/pause, and a full-width volume `VolumeLevel` with 1 % steps, most of them quiet. Rows for an empty channel say
  "Nothing on Music. Browse music" with a link.
- The music level draws the ducked volume as a lighter segment while speech plays, so it is
  clear why music got quieter.
- "Pause both" / "Play both" is the one primary button (law A2). In One-at-a-time mode, "Play
  both" switches the mode to Both together for this session and says so in a toast.
- Changes apply live; there is no Save. Duck switch and level are the same values as
  Settings › Playback › Two channels (MAP.md nesting rule 3: the setting is the default, the
  mixer is the moment).

### Phone volume buttons

The hardware buttons change the **phone's media volume**, which scales both channels together.
This keeps the buttons predictable. The per-channel balance stays in the Mixer.

- While the Mixer sheet is open, the volume buttons move the **focused channel's** level
  instead, and the system volume panel is not shown. This needs Qt to deliver
  `Key_VolumeUp/Down` to the app and let it swallow them on Android and iOS. Check this on a
  device in the build step. If either platform can't do it, the buttons stay on media volume
  there, and the plan loses nothing else.
- Muting with the phone's mute switch or volume 0 pauses nothing; it is the user's choice.

## 4. Desktop

- **Player bar** shows the focused channel. The **side strip** above it (today's `SideChannel`)
  shows the other one: kind icon, cover, title, its play/pause, a small volume level, close.
  Its title swaps focus. The bar and the strip trade places with a short vertical slide.
- **Volume icon** in the player bar opens the **Mixer popover**: the same content as the phone
  Mixer sheet, as a frosted panel growing from the icon (M2). Scrolling over either level
  changes it.
- **Now playing (south station)** gets the same channel tabs above the cover as the phone. The
  right panel shows the shown channel's lists.
- **Tray menu**: one block per channel, with title, play/pause and "Bring to front", then
  "Pause both" and "Mixer…".
- **MPRIS** (Linux), Windows media overlay and macOS Now Playing show the focused channel. When
  focus changes, the session's metadata changes with it. (A second MPRIS player for the other
  channel is possible later. It isn't planned now, because desktop widgets would then show two
  players and media keys would become ambiguous.)
- **Keys** (added to INPUT.md): `C` swaps focus, `Shift+M` opens the Mixer, `Shift+Space` pauses
  or plays both.
- **Wide** class: the docked right column gets a compact Mixer at the top while two channels
  are loaded.

## 5. Where you see each channel

| Place | One channel | Two channels |
|---|---|---|
| Phone mini player | Disc pill | Two-row card (focused on top) |
| Phone Now playing | One page | Channel tabs + two pages |
| Desktop player bar | That channel | Focused channel |
| Desktop side strip | Hidden | The other channel |
| Notification / lock screen | That channel | Focused channel + "Switch to …" and "Mixer" actions |
| Home | Continue shelf as usual | Continue shows a small "playing" dot on both items |
| Taskbar / dock | Playing dot on its destination | Dots on both destinations (Library and Music) |

## 6. System events

How the platform's audio events hit each channel. "Both" means each channel that was playing.

| Event | Speech | Music | Afterwards |
|---|---|---|---|
| Headphones unplugged / Bluetooth disconnects | Pause | Pause | Nothing resumes by itself |
| Phone call or another app takes audio for good | Pause | Pause | Nothing resumes by itself |
| Short interruption (call ends, another app's short sound) | Pause | Pause | Both resume what was playing before, after a 1 s fade in |
| Navigation prompt or notification sound (transient duck) | Lower to 30 % | Lower to 30 % | Back to their levels |
| Headset play/pause button | Toggles the focused channel only | | |
| Headset double / triple press | Next / previous in the focused channel | | |
| Lock screen / notification play-pause, seek, skip | Focused channel | | |
| Notification action "Switch to Music/Speech" | Swaps focus; the notification shows the new focus | | |
| Notification action "Mixer" | Opens the app on the Mixer sheet | | |
| App swiped away (Android) | Playback stops (the media service ends) | | Both items and positions are saved |

Platform notes for the build step:
- **Android**: one `MediaSession` for the app, always showing the focused channel, with the
  two custom actions above. Audio focus is requested once for the app, not per channel. Qt
  Multimedia has no audio-focus handling (checked in 6.10), so the app does it (`Focus.java`) and
  `MediaRemote` pauses and resumes both channels. Android lowers the volume for short sounds itself.
  Read-aloud speaks through Android's speech service and has no media service yet: it can stop with the screen off.
- **iOS**: one `AVAudioSession` (playback category) and `MPNowPlayingInfoCenter` for the
  focused channel. Remote commands go to the focused channel.
- **Desktop**: there is no audio focus. Unplugging headphones is only detected where Qt reports
  the output device change (`QMediaDevices::audioOutputsChanged`). On that event both channels
  pause.

## 7. Sleep timer with two channels

- The sleep sheet gets a **scope** row while two channels are loaded: *Both* (default),
  *Speech only*, *Music only*. With one channel it is hidden.
- "End of chapter" is only offered when Speech is in scope, and counts Speech's chapter.
- The fade (Settings › Playback › Sleep timer fade) fades every channel in scope together.
- The countdown shows in the focused row of the mini player and the player bar. If the scope
  is the other channel only, it shows in that channel's row instead.

## 8. Edge cases

| Case | Behaviour |
|---|---|
| Speech is paused, music plays, then Speech's queue item ends | Nothing changes on Music. Focus does not move, because Speech is still loaded |
| Music's queue ends while Speech is paused | Music unloads, focus moves to Speech (rule 3), Speech stays paused |
| Starting read-aloud while an audiobook is loaded | Read-aloud is Speech, so it replaces the book with the Undo toast; the book's place is saved |
| Crossfade | Only inside the Music channel between songs. Never between channels |
| Trims | Per item, unchanged |
| Ducking while Speech is paused | No ducking; music goes back to its own level over 400 ms |
| Both paused for 30 min (phone) | Both stay loaded; the media service may stop, the notification goes; reopening restores both |
| Account switch | Both channels stop and unload (today only main stops and side unloads) |
| Offline | Each channel follows law FB6 separately; a non-downloaded queued item is skipped with a toast |
| Accent from cover with two channels | Follows the focused channel, crossfading over `medium` on a swap |

## 9. What changes in code

No new module. All of it is in `player` and `app`, with the QML in `qml/components`, `qml/mobile`
and `qml/desktop`.

| Where | Change |
|---|---|
| `ChannelMixer` | Expose `speech` and `music` engines (by kind, whichever of main/side holds it) and `focus` ("speech" / "music"). Add `mode` (oneAtATime / both, saved), `pauseAll()`, `playAll()`, `swapFocus()`. Apply the mode when an item starts. Pausing the other channel, focus and the two queues are business logic, so they belong in C++ (AGENTS.md rule 5) |
| `PlaybackQueue` | Two instances, one per kind. `AppContext` picks the queue by the item's kind instead of `m_queueEngine` |
| `AppContext` | `Player` in QML becomes the focused engine (a property that changes on swap) instead of the fixed main engine. MPRIS, tray and the cover accent follow `focus`. Account switch unloads both |
| `SleepTimer` | `scope` (both / speech / music) |
| `Mpris`, the Android service, iOS now-playing | Follow `focus`; add the two notification actions |
| QML | `MiniPlayer` two-row card, `ChannelTabs` (LineTabs with playing dots), `MixerPanel` (used as the phone sheet, desktop popover and Wide column), `SideChannel` restyled with swap on title |
| Tests | `tests/`: pick/route by kind (exists); mode applied on start; focus rules 1–3; queue chosen by kind; sleep scope |

ARCHITECTURE.md's player section gets the focus, mode and two-queue design in the PR that
builds it (AGENTS.md rule 4).

## 10. Test checklist

Run on a phone (Android) and on desktop. Each line is one check.

1. Book playing, start an album in One-at-a-time mode: the book pauses, the toast offers "Play
   both", and the card shows two rows with Music on top.
2. Press "Play both": both play, music ducks, and the ducked segment shows in the meter.
3. Tap the book row's title: the rows swap, the notification shows the book, and the headset
   button now pauses the book.
4. Mixer: drag the music level to 20 %, close and reopen the app: still 20 %.
5. Unplug headphones: both pause. Plug in and press play on the card: only the focused channel
   plays (One-at-a-time) or both (Both mode).
6. Phone call: both pause, and both resume when it ends.
7. Sleep timer 5 min, scope Both: both fade out together.
8. "Play next" on a song while the book is focused: it lands in Music's queue, not the book's.
9. Swipe the music row down: music stops, Undo brings it back at the same position.
10. Narrow desktop window (phone layout): the same card and sheet as on the phone.
