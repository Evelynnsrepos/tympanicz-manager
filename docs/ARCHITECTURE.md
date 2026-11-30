# Architecture

How Tympanicz is split into modules, what each owns, and how data moves.
Update this file **before** adding a module, dependency, table or theme token.

## Layers

```
 QML UI shells (desktop / mobile)          qml/
        │  properties, signals, invokables
 App wiring (AppContext)                    src/app/
        │
 ┌──────┼──────────┬───────────┬──────────┬──────────┐
 player  library   downloads   sync       theme      src/<module>/
 │       │         │           │
 sources ──────────┴───────────┘                     src/sources/
 │
 abs (Audiobookshelf HTTP client)                    src/abs/
 core (shared types, settings, logging)              src/core/
```

Arrows point down only. A lower module never includes a higher one.
`core` may be used by everyone. QML only sees objects registered by `app`.

## Modules

| Module | Folder | Owns | Status |
|---|---|---|---|
| core | `src/core/` | `MediaItem`, `Chapter`, `Progress`, `TrimRegion` types; `Settings` (QSettings wrapper); logging | step 2 |
| abs | `src/abs/` | Audiobookshelf REST + socket client: login, token storage, libraries, items, progress, file download URLs | step 2 |
| sources | `src/sources/` | Non-Audiobookshelf sources. `YouTubeSource`: search + audio streams via a user-chosen Invidious instance, ids `yt:<videoId>` (not synced, not downloadable). `NavidromeSource`: Subsonic API music server (albums, playlists, search, streams, scrobbles), ids `nd:<songId>`, offline via `DownloadManager::downloadDirect`. `FetchClient`: client for the self-hosted tympanicz-fetch downloader (see below) | step 4 |
| library | `src/library/` | Local SQLite cache of libraries, items, chapters, bookmarks, playlists, trims, play history. QML list models | step 2 |
| downloads | `src/downloads/` | Download queue, resume, storage limits, auto-delete after finish, local file lookup | step 2 |
| sync | `src/sync/` | Offline-safe progress queue: writes locally first, flushes to server when online, last-write-wins by timestamp | step 2 |
| player | `src/player/` | `PlayerEngine` (two-deck playback), `PlaybackQueue` (order, shuffle, repeat; unit-tested), speed, `SleepTimer`, trims, `Mpris` (Linux) | step 2 / 4 |
| theme | `src/theme/` | `ThemeEngine` (tokens, live edits, save/import/export, system palette, cover accent), `ImageCache` (image links -> local files), `ImagePalette` (colors from images) | step 3 |
| lyrics | `src/lyrics/` | `Lyrics`: synced/plain lyrics from LRCLIB, LRC parsing (unit-tested), current line | step 4 |
| ebook | `src/ebook/` | `EbookReader`: download + cache, EPUB unzip (QZipReader, private Qt API), spine/TOC, chapter HTML for QML, reading position | step 4 |
| app | `src/app/` | `main.cpp`, `AppContext` that builds every module and registers them with QML; `Tray` (system tray) | step 1 |

QML:

| Folder | Contents |
|---|---|
| `qml/components/` | Reusable themed controls (buttons, cards, sliders, cover art, glass panel) |
| `qml/desktop/` | Desktop shell: sidebar, library grid, now playing panel, mini player |
| `qml/mobile/` | Mobile shell: bottom nav, full-screen player, swipe gestures |
| `qml/pages/` | Pages shared by both shells: login, home, library, downloads, settings |
| `qml/` root | `Main.qml` picks the shell by screen size / platform |

## Player engine design

Built on Qt Multimedia with **two decks** (two `QMediaPlayer` + `QAudioOutput` pairs).
One deck plays; the other is idle until a transition is needed.

- **Track trims** (skip intro/outro/bad parts, or keep one section): before playback
  reaches a trim start, the idle deck loads the same file, seeks to the trim end,
  and starts; volumes crossfade over the trim's fade length; decks swap.
  With fade length 0 the active deck just seeks.
- **Crossfade / gapless between tracks** uses the same deck swap.
- **Sleep timer** fades the active deck's volume, then pauses.
- **Speed** is `QMediaPlayer::setPlaybackRate`, stored per item.
- An **equalizer** needs raw samples, which `QMediaPlayer` doesn't expose. When we
  get there (step 4), the engine moves to `QAudioDecoder` + `QAudioSink` with our
  own mixing. The deck interface stays the same so callers don't change.

## Data storage

- **Progress store**: `progress.json` in the app data dir (local records + pending uploads).
- **SQLite** (`QtSql`) for the library cache, playlists, trims and history: added in step 4.
- **Downloads** in the app data dir under `media/<serverId>/<itemId>/`.
- **Settings** in `QSettings`. Server tokens in the OS keychain where available.
- **Themes** as JSON in `themes/` (built in) and the user data dir (user themes).

## Theme tokens

A theme file is JSON. Current tokens (extend here first):

```
name, mode (light|dark), followSystem (bool), generatedFrom (image the colors came from),
colors: background, surface, surfaceAlt, text, textMuted, accent, accentText, border,
background: image (path | file:// | http(s) | imgur page link), fit (cover|tile|center|stretch),
            dim (0..1), paletteFromImage (bool),
effects: windowOpacity (0..1), surfaceOpacity (0..1), blurRadius (0..64), shadow, accentFromCover,
shape: radius, radiusSmall,
spacing: unit,
font: family, size
```

`"followSystem": true` takes colors from the system palette (Qt platform theme; on GNOME that is
the GTK theme via the portal) and re-applies when the desktop theme changes.
Remote images are downloaded once into `<AppData>/themes/images/` (`ImageCache`).
`ImagePalette` derives colors from an image (unit-tested in `tests/test_theme.cpp`).
Surfaces get `surfaceOpacity` as alpha, so every panel turns translucent over the background image.

## Server-side companions (`server/`, `tools/`)

Not part of the app build; Python, tested by `.github/workflows/music-server.yml`. Design: [MUSIC_PIPELINE.md](MUSIC_PIPELINE.md).

| Part | Folder | Owns |
|---|---|---|
| tympanicz-fetch | `server/fetch/tympanicz_fetch/` | yt-dlp download service: `api` (HTTP), `store` (SQLite jobs/items/tracks/subscriptions), `worker` (queue, playlist sync, subscriptions), `ytdlp_runner` (presets, tags, covers), `matcher` + `titles` (search matching), `importers` (lists, Spotify), `subsonic` (Navidrome) |
| Spotify export | `tools/spotify-export/` | Standalone script: Spotify Web API or data-download zip -> `tympanicz-import/1` JSON |

## Packaging and releases

- Flatpak manifest: `packaging/flatpak/`. Runtime: `org.kde.Platform`.
- CI: `.github/workflows/build.yml` (compile on Linux/Windows/macOS) and
  `.github/workflows/flatpak.yml` (build Flatpak, publish repo to GitHub Pages).
- `.github/workflows/android.yml` builds an arm64 APK and attaches it to the rolling `nightly` release.
- iOS packaging lands in step 4.

## Audio cleanup

`AudioCleanup` (exposed as `Player.cleanup`) owns pitch correction and the optional processing path. When an option is on, each deck sends decoded audio to a `QAudioBufferOutput` instead of a `QAudioOutput`. `CleanupDsp` (voice EQ, gate, leveler, silence detection) processes it, and a per-deck `QAudioSink` plays it. Deck volume goes through `PlayerEngine::setDeckVolume`, which covers both paths. When a silence is detected, the active deck plays at up to 2.5× until sound returns.
