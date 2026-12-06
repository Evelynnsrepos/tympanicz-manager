# Tympanicz design language

"Material You, but cleaner and more bubbly." Soft rounded shapes, calm dark greens, flowing
organic waves, and one bright accent used sparingly. Everything here is expressed as theme
tokens, so any theme can adopt the look and users can turn parts of it off.

![Original mobile sketch](media/design-language-sketch.png)

The planned next layout (desktop Stage, mobile dock, motion tokens) is in [UI-PLAN.md](UI-PLAN.md).
The loud second look, **Signal** (now the default theme), is in [ui/SIGNAL.md](ui/SIGNAL.md); this page describes Forest.

The reference theme is **Forest** (`themes/forest.json`).

## Principles

1. **Bubbles, not boxes.** Every surface is rounded. Tiles and cover art use the large radius;
   chips and small controls use the small radius; pills are fully round (height / 2).
2. **Flat color, few layers.** Solid fills, no drop shadows, no borders on tiles. Depth comes
   from lighter shades of the same hue, not from shadows.
3. **Waves carry the motion.** Organic wave ribbons sit in *wave zones*: the band under the page
   header and the strip behind the player bar or phone dock, never behind text (UI-PLAN §2, law V2).
   The progress bar is a wave. Nothing else is decorative.
4. **One loud color.** Mint is the working accent (buttons, active icons, progress). Pink
   (`accentAlt`) is a rare highlight: the splash mark, a "new" dot, a favourite.
5. **Content first.** Cover art is the largest thing on any screen. Text is short, and the
   chrome is line icons in the accent color.

## The rice standard

The bar is a desktop screenshot that would do well on r/unixporn. Every screen should pass
this checklist:

- **One cohesive palette.** All colors come from the theme. Nothing off-palette, not even
  in a disabled state.
- **See-through, not opaque.** On desktop the window lets the wallpaper through
  (`windowOpacity`), the compositor blurs it, and panels are frosted (`surfaceOpacity`).
- **Soft glow on the hero.** The spinning disc, the big cover and the wave progress carry a
  faint halo in the accent color (`glow`). Nothing else glows.
- **Generous rounding and air.** Large radii, a 10 px spacing unit, and no element touches
  another or the screen edge.
- **Tall type.** Condensed, vertically elongated faces only: League Gothic Condensed for
  titles (`font.display`), Sofia Sans Extra Condensed for everything else (`font.family`). Titles and navigation are
  uppercase and tracked out; secondary text is `textMuted` rather than a smaller size.
- **No noise.** No borders on tiles, no drop shadows, no gradients behind text.

## Palette (Forest)

| Token | Hex | Use |
|---|---|---|
| `background` | `#1d3a22` | Dark forest green, every screen |
| `surface` / `surfaceAlt` | `#24472b` / `#2d5636` | Sheets, dialogs, mini player |
| `tile` | `#4f8259` | Library tiles before the cover loads |
| `waveDeep` | `#2f8f5e` | Back wave ribbon |
| `waveMid` | `#33c283` | Middle wave ribbon (teal) |
| `waveLight` | `#adfcc4` | Front ribbon, disc rim |
| `accent` | `#adfcc4` | Icons, controls, progress (mint) |
| `accentText` | `#16301b` | Text on the accent |
| `accentAlt` | `#ff5fbf` | Rare highlight (pink) |
| `text` / `textMuted` | `#e8fff0` / `#9fcbb0` | Body and secondary text |

`gradient` (top to bottom): `#12f01e` → `#33ff99` → `#ff5fbf` → `#33c283` → `#2e7a50` → `#1d3a22`.
It is for large hero surfaces (splash, empty states, onboarding), never behind text.

Themes that don't set the new colors fall back: `waveDeep` → `surfaceAlt`, `waveMid` → a
darker `accent`, `waveLight` → `accent`, `accentAlt` → `accent`, `tile` → `surfaceAlt`,
`gradient` → `accent`, `accentAlt`, `background`.

## Typography

Both faces ship with the app (`fonts/`, SIL OFL), so a theme can name them on any platform.

| Use | Face | Size (× `font.size`) | Style |
|---|---|---|---|
| Page title (`Heading` level 1) | `font.display` | 3.6 | uppercase, line height 0.9 |
| Section / shelf title (level 2) | `font.display` | 1.6 | uppercase, tracking 1.5 |
| Labels, taskbar, captions (level 3) | `font.family` bold | 0.95 | uppercase, tracking 2.5, `textMuted` |
| Body | `font.family` | 1 | sentence case |

Forest sets `font.size` 19: extra condensed faces are narrow, so a larger size makes them tall
rather than wide.

## Icons

Line icons from [Lucide](https://lucide.dev) (ISC), drawn by `Icon.qml` in any theme color and
squeezed to 84 % width so they stand tall like the type. Never emoji or text glyphs.
`qml/components/icons.js` holds the path data; regenerate it with `scripts/icons/mkicons.py`
when adding one. Toggles (shuffle, repeat, sleep) are muted when off and accent with a dot when on.
The play button is the one solid icon, on an accent circle with the glow.

## Navigation: the accent line

Selection is always a **3 px vertical accent line** with the glow, never a filled pill.

- **Desktop taskbar** (`Taskbar.qml`): a frosted vertical bar the full height of the window.
  Labels run bottom to top like book spines. The line sits on the bar's outer edge and slides
  (280 ms, ease-out) to the current entry. The wordmark sits at the top (the drawn logo will
  replace it), Settings and the account ring at the bottom. It docks left by default; right is
  a setting (Settings → Appearance, or right-click the bar).
- **Library switcher and phone navigation** (`LineTabs.qml`): a horizontal row of tall titles;
  the current one is lit and has the line to its left.

## Shape and spacing

| Token | Forest | Use |
|---|---|---|
| `shape.radiusLarge` | 28 | Tiles, big cover art (defaults to `radius`) |
| `shape.radius` | 18 | Sheets, cards, dialogs |
| `shape.radiusSmall` | 12 | Buttons, fields, small covers |
| `spacing.unit` | 10 | Grid gutter = 1 unit, screen margin = 2 units |

## Decorations (`effects`)

| Token | What it turns on |
|---|---|
| `waves` | `WaveBackdrop`: three ribbons inside a wave zone (`decor.waveZone`: header, bar, both or off). |
| `discCover` | Mini player shows the cover as a spinning CD (`Disc`), with previous / play-pause / next. It pauses with playback. |
| `wavyProgress` | The now-playing progress bar draws the played part as a wave. |
| `glow` (0..1) | Accent halo on the disc, the big cover and the wave progress (`GlowEffect`). Forest uses 0.55. |

Forest also sets `windowOpacity` 0.9, `surfaceOpacity` 0.78 and `blurRadius` 24 for the frosted look.
The decorations are toggles in Settings → Theme → Decorations.

## Screens (from the sketch)

**Library (home).**
- Top bar on the background, line icons in the accent: profile/account (round) and settings
  on the left, then audiobooks, ebooks and playlists as section switches. Search sits just
  below on the left.
- Below it, a 3-column grid of rounded-square tiles (`radiusLarge`) mixing playlists, books
  and ebooks.
- Wave ribbons sit in the band under the header and behind the dock, never under the grid.
- Bottom-left is the spinning disc mini player, with previous, pause and next to its right.

**Now playing.**
- Title at the top, then a large rounded cover (`radiusLarge`).
- Previous / play / next as large accent glyphs, then the wavy progress bar.
- A row of repeat, shuffle and player settings.
- A thin divider, then the chapter list.

**Splash.**
- Full-bleed `background` with a vertical river of wave ribbons (`waveMid`, `waveLight`).
- The pink (`accentAlt`) mark sits in the center.

## Motion

- Disc: one turn every 9 s, linear. It pauses in place and never snaps back.
- Press: tiles scale to 1.03 over 120 ms.
- Prefer slow, continuous motion over bouncy springs. Waves are static for now, which saves
  battery on phones.

## Status

Done:
- The desktop taskbar, the tall typography, the page section tabs (`LineTabs`) and the phone dock.
- Tokens in `ThemeEngine`, the Forest theme, `WaveBackdrop`, `Disc`, rounded cover masking,
  the wavy `Seekbar`, the accent glow, the frosted Forest look, and the editor toggles.

- The 3-column phone grid (`Ui.columns`, tiles from 100 px on phones).

Still open:
- The splash screen.
- Repeat and shuffle on the now-playing screen.
