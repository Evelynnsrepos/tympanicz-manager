# Signal: the loud look

Signal is a second visual language for Tympanicz, next to the calm Forest look
([design-language.md](../design-language.md)). It takes its cues from the graphic language of
sci-fi game interfaces: a black screen of flat signal colours, huge expanded type cropped at
the edges, mono data readouts, segmented rings, pixel blocks, and motion that cuts instead of
glides. It is inspiration only: every glyph, cover, mark and word in the app is our own.

Live mockup with motion: `design/signal/mockup.html` in the project files (desktop home,
desktop Now playing, phone home and Now playing, motion lab, palette and type).

**Status (2026-12-06):** steps 1–7 of the build order are done; Signal is the default theme for
new installs and Forest stays in Settings › Appearance.

**Layout does not change.** The Stage, taskbar, phone dock, stations, sheets and flows from
[UI-PLAN.md](../UI-PLAN.md) stay exactly as they are. Signal changes only the skin and the
motion, and it does so through theme tokens, so Forest and every user theme keep working and
any theme can borrow single Signal pieces (a ticker band, a segment ring) without the rest.

## 1. The language

| Part | Signal | Forest (today) |
|---|---|---|
| Ground | Void black `#030305`, faint 16 px dot grid, crosshair marks at panel corners | Forest green |
| Colour | Flat floods: ultramarine `#2b3dff`, acid lime `#c8ff1e`, signal red `#ff2d14` for alerts, cyan `#4dffe6` as a rare spark | Mint + pink |
| Shape | Square corners everywhere; corner brackets on focus and hover | Bubbles |
| Titles | Archivo Expanded 800/900, caps, underscores for spaces (`GOOD_EVENING`) | League Gothic, tall |
| Data | Space Mono: times, counts, status lines (`CH_02 // 12:34 / 32:30`) | Sofia Sans |
| Progress | Counted, not poured: segment bars, a 60-segment ring around the cover | Wave |
| Wave zone | Ticker band: running caps text on a blue strip, red when something needs you | Wave ribbons |
| Missing cover | Pixel-block art from the title (two colours, cropped initials, a catalogue code) | Letter |
| Motion | Hard steps: decode, slice cut, block wipe, segment tick, two-frame flood | Eased glides |

### Colour roles

| Token | Signal | Use |
|---|---|---|
| `background` | `#030305` | Every screen |
| `surface` / `surfaceAlt` | `#0a0c15` / `#10132a` | Sheets, mini player, cells |
| `border` | `#1d2350` | Hairlines, empty segments |
| `accent` / `accentText` | `#c8ff1e` / `#000000` | Active item flood, play button, filled segments |
| `accentAlt` | `#2b3dff` | Ticker band, active tab, outer ring |
| `alert` (new) | `#ff2d14` | Sleep about to fire, errors, offline band |
| `waveLight` | `#4dffe6` | Spark: chapter ticks on the ring, rare dots |
| `text` / `textMuted` | `#eef0ff` / `#8890c0` | Body, secondary (4.5:1 on void) |

Active items are a **flood** (solid accent block, black text), never a tint or an underline.

## 2. Motion

Signal motion is fast and stepped. Nothing slides farther than it has to, and nothing fades
when it can cut. Every piece goes through `Motion` and honours `Motion.reduce` (then it becomes
the same short cross-fade Forest uses).

| Event | Forest | Signal |
|---|---|---|
| Title or track changes (`Swap`) | old rises out, new rises in | **Decode**: characters resolve out of block glyphs `█▓▒░▚▞_/` left to right in 8 steps |
| Page change (taskbar, dock) | cross-fade | **Slice cut**: the old page tears into 3 bands that jump sideways for 4 frames, then cut |
| Sheet, dialog, header reveal (`Wipe`) | travelling edge | **Block wipe**: a 12 × 8 block grid fills in random order (stepped), then clears onto the new content |
| Station change (Stage camera) | sweep, 420 ms | **Snap**: the same camera with an expo curve at about 200 ms |
| Progress, level, volume | smooth fill | **Tick**: segments switch on one at a time |
| Now playing ring | disc turns | Outer ring turns in 6° notches, inner ring counts progress |
| Playback starts | none | **Flood**: the player panel flashes accent for 2 frames (at most once a second) |
| Hover on a cover | scale 1.03 | Corner brackets snap on, title decodes once |

Safety: the flood and the slice cut never repeat faster than once a second, never cover more
than the player panel or the page, and both are off when `Motion.reduce` is on or the user
turns off "Flashes" in Appearance. No full-screen flashing.

## 3. Theme tokens (also in ARCHITECTURE.md)

New tokens, each with a default that keeps today's look:

```
colors:  alert                                   // default #e5484d
font:    mono                                    // data face; default: font.family
motion:  style (glide|signal)                    // default glide
         // signal: snap curves (OutExpo / InExpo / InOutExpo), Swap decodes, Wipe uses blocks,
         // page changes slice-cut, Level and Seekbar tick
decor:   band (waves|ticker|off)                 // what fills the wave zone; default waves
         grid (bool)                             // dot grid + crosshair marks behind pages
         brackets (bool)                         // corner brackets on hover / focus
effects: progress (wave|line|segments)           // replaces wavyProgress (still read as fallback)
         ring (bool)                             // segment ring around Now playing cover and mini player
         pixelCovers (bool)                      // pixel-block art for missing covers
         flood (bool)                            // two-frame flash on play
type:    preset (tall|round|wide)                // wide = Archivo Expanded + Space Mono
         underscore (bool)                       // titles and nav use _ for spaces
```

`themes/signal.json` sets all of them. Fonts are bundled under SIL OFL in `fonts/`:
Archivo Expanded (Medium, ExtraBold, Black instances) and Space Mono (Regular, Bold).

## 4. Module and file plan

All new QML stays well under 600 lines; each file starts with a header comment.

| File | New / changed | Job |
|---|---|---|
| `src/theme/ThemeEngine.*` | changed | New tokens and getters above; `wide` type preset |
| `src/app/main.cpp`, `CMakeLists.txt` | changed | Register the new fonts |
| `themes/signal.json` | new | The Signal theme |
| `qml/motion/Motion.qml` | changed | `signal` flag, snap curves |
| `qml/motion/Swap.qml` | changed | Decode mode when `Motion.signal` |
| `qml/motion/Decode.qml` | new | Text that resolves out of block glyphs (used by Swap, hover, titles) |
| `qml/motion/Wipe.qml` | changed | Block mode when `Motion.signal` |
| `qml/motion/BlockWipe.qml` | new | The stepped block-grid cover/uncover |
| `qml/motion/SliceCut.qml` | new | Three-band tear for page changes (ShaderEffectSource bands, no custom shader) |
| `qml/motion/Flood.qml` | new | Two-frame accent flash, rate limited |
| `qml/components/TickerBand.qml` | new | Running caps strip for the wave zone |
| `qml/components/GridBackdrop.qml` | new | Dot grid and crosshair marks |
| `qml/components/SegmentRing.qml` | new | 60-segment progress ring with notched outer ring and chapter ticks |
| `qml/components/Segments.qml` | new | Segment bar used by Seekbar, Level and card progress |
| `qml/components/PixelCover.qml` | new | Procedural pixel-block cover (Canvas, seeded by title) |
| `qml/components/Brackets.qml` | new | Corner brackets for hover and focus |
| `Heading`, `Seekbar`, `Level`, `Cover`, `ItemCard`, `PageScaffold`, `PlayerBar`, `BottomDock`, `MiniPlayer`, `NowPlayingStation`, `NowPlayingSheet`, `DesktopShell`, `MobileShell`, `ThemeEditor`, `AppearanceSettings` | changed | Read the new tokens; no layout changes |

Hard-coded pills (`radius: height / 2`) become `Theme.radius`-driven so square themes are square.

## 5. Build order

1. Tokens, fonts, `signal.json`, ARCHITECTURE.md. Switching to Signal already gives colours,
   square corners and the new faces.
2. Type: `wide` preset, underscores in `Heading` and the taskbar, mono readouts.
3. Backdrop: `GridBackdrop`, `TickerBand` in the wave zones.
4. Progress: `Segments` in Seekbar, Level and cards; `SegmentRing` on Now playing and the mini player.
5. Motion: snap curves, Decode in Swap, BlockWipe in Wipe, SliceCut on page changes, Flood on play.
6. Covers and hover: `PixelCover`, `Brackets`, decode on hover.
7. Settings: theme editor switches for the new tokens, a "Flashes" switch, Signal in the theme list.
8. Pass over every screen on both shells, add Signal to the flow walk, screenshots.
