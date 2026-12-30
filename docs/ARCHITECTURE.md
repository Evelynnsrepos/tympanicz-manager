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
| core | `src/core/` | `SecretStore` (OS keychain via QtKeychain: every token and password goes here, never into QSettings), `HomeNetwork` (LAN host check, http for typed LAN addresses), `ZipFile` (read-only zip access); planned: shared types, logging | step 2 |
| account | `src/account/` | `Profile`: local Tympanicz account (permanent UUID, name), GDPR export and wipe. `LocalDocs`: allow-list of what syncs. `SyncClient`: link / sign in / two-way sync with the user's own `tympanicz-sync` server. See ACCOUNTS.md | step 5 |
| server | `server/` | `tympanicz-sync`, separate CMake project + Docker image (Qt HttpServer, SQLite). Never linked into the app | step 5 |
| abs | `src/abs/` | Audiobookshelf REST + socket client: login, token storage, libraries, items, progress, file download URLs | step 2 |
| sources | `src/sources/` | Non-Audiobookshelf sources. `YouTubeSource`: search + audio streams via a user-chosen Invidious instance, ids `yt:<videoId>` (not synced, not downloadable). `NavidromeSource`: Subsonic API music server (albums, playlists, search, streams, scrobbles), ids `nd:<songId>`, saved by `DownloadManager`; liked songs and plays made offline wait in `navidrome.json` (`NavidromeSync.cpp`); artist pages and similar songs in `NavidromeDiscover.cpp`. `SongMatch`: picks the wanted song from search results (pure, unit-tested). `FetchClient`: client for the self-hosted tympanicz-fetch downloader (see below) | step 4 |
| adding | `src/adding/` | Files the user drops on the window (or chooses). `FileSorter`: which files belong together, and audiobook, ebook or music (pure, unit-tested). `TagReader`: tags and length through Qt Multimedia. `FileAdder` (`AddFiles` in QML): the list in the "Add files" sheet, and the uploads: books in one request to Audiobookshelf's `/api/upload` (`AbsUpload` in `abs`), music file by file to tympanicz-fetch's `/upload`. In a Flatpak the files come through the FileTransfer portal | step 4 |
| library | `src/library/` | Local SQLite cache of libraries, items, chapters, bookmarks, playlists, trims, play history. QML list models. `OfflineMusic` (`Offline` in QML): the albums and playlists kept on this device; it looks for new songs in them and downloads those. `MixPlaylists` (`Mixes` in QML): the user's own playlists that mix music server and YouTube songs. `PlaylistFile` + `MixImporter` (`MixImport`): playlists from a Spotify data download, each song looked up in the music server, then on YouTube | step 2 |
| media | `src/media/` | Between the servers and the players and downloads. `MediaStore` (its API, `Media` in QML) and `MediaWorker` (its own thread), `RemoteFile` (one file being fetched in pieces, with retries), `ByteRanges` (which pieces are here; unit-tested), `StreamServer` (gives the pieces to the player on 127.0.0.1). See "Streaming and downloads" | step 4 |
| downloads | `src/downloads/` | Download queue (books, parts of books, episodes, ebooks, songs), going on after restarts, storage limits, keeping ahead of the listener, auto-delete after finish, local file lookup (`DownloadFolder.cpp`). `MadeBook`: a book made on this device as files (`meta.json`, the text in `book.json`, one `.m4a` and its text (`.lrc`) per chapter, cover), growing chapter by chapter (unit-tested) | step 2 |
| sync | `src/sync/` | `ProgressSync`: offline-safe progress queue: writes locally first, flushes to server when online, last-write-wins by timestamp. `ListenLog`: listening time the server doesn't know yet, sent later as playback sessions (`/api/session/local-all`, safe to send twice). `Handoff`: what each channel plays, its place and its queue in `queue/<channel>.json`, offered on the user's other devices | step 2 |
| podcasts | `src/podcasts/` | `Podcasts`: subscriptions on the Audiobookshelf server, finding shows, new episodes, older ones from the feed (see "Podcasts"; unit-tested) | step 4 |
| transfer | `src/transfer/` | Setting up one device from another with a QR code (see "Setting up a second device"; unit-tested). `SetupTransfer` (`Transfer` in QML): the steps. `SetupBundle`: what goes over. `DeviceLink`: the two devices finding each other. `SecretChannel` and `Curve25519`: the encrypted line. `QrCode`: drawing the code, `QrScanner`: reading it (Android, with ZXing-C++, fetched by CMake). `LoginVault` (`Logins` in QML): the server logins kept on the sync server, see ACCOUNTS.md | step 4 |
| wrapped | `src/wrapped/` | The yearly wrapped (see "Yearly wrapped"). `PlayLog`: songs played on this device, per month. `YearStats`: the numbers of a year (pure, unit-tested). `Wrapped`: collects them and saves, copies and shares the cards as pictures | step 4 |
| player | `src/player/` | `PlayerEngine` (two-deck playback), `AudioCleanup` and `PcmOutput` (decoded audio on its way to the speakers: cleanup, joining songs), `ChannelMixer` (Speech and Music channels, focus, mode, per-channel volume, ducking), `PlaybackQueue` (one per channel: order, shuffle, repeat; unit-tested), speed, `SleepTimer`, trims, `Mpris` (Linux) | step 2 / 4 |
| theme | `src/theme/` | `ThemeEngine` (tokens, live edits, save/import/export, system palette, cover accent), `ImageCache` (image links -> local files), `ImagePalette` (colors from images), `ShellColors` (live colors from the desktop shell's color file), `ThemeInstaller` (themes from GitHub links) | step 3 |
| lyrics | `src/lyrics/` | `Lyrics`: synced/plain lyrics from LRCLIB, LRC parsing (unit-tested), current line. `SpokenText` and `ReadAlong`: the text of made audiobooks in time with the voice ([READ-ALONG.md](READ-ALONG.md)) | step 4 |
| ebook | `src/ebook/` | `EbookReader`: download + cache, EPUB unzip (QZipReader, private Qt API), spine/TOC, chapter HTML for QML, reading position; `ComicBook`: comic archives to numbered page pictures (see "Comics"); `AudiobookMaker`: ebook, PDF (`r4u extract`) or text file -> audiobook, and which chapter is made when (see below); `ChapterVoice`: speaks one chapter through the system voice, Piper or Read4U (`r4u synth`) and encodes it (external programs are optional and started through `HostProgram.h`, on the host from inside the Flatpak); `ShelfUploader` (`Shelf` in QML): puts made books on the user's Audiobookshelf server; `Read4USetup` (`Read4U` in QML): where `r4u` is and whose settings it uses (the usual Read4U setup, or `READ4U_APP=tympanicz`), prepares every `r4u` process, voice and device through `r4u info`/`use`/`device` (unit-tested); `TextBook`: plain text file -> chapters of sentences (unit-tested) | step 4 |
| making | `src/making/` | Audiobooks made on another device ([REMOTE-MAKING.md](REMOTE-MAKING.md)): `MakeWorker` makes them here for the user's other devices, `SharedBooks` shows every device the books of all and has more of them made, `MakeRequests` asks a computer (documents over the sync server, `JobDocs`) or the server (`BookTags` on Audiobookshelf), warns when the server steps in and can stop it; `BookSender` uploads a local file first |
| app | `src/app/` | `main.cpp`, `AppContext` that builds every module and registers them with QML (`AppMedia.cpp`: where audio comes from and what goes on offline); `Tray` (system tray); `ItemActions` (the one action set per item, law A1, as `Actions`, with the pure rules in `ActionRules.h`); `Autoplay` (similar songs when the music queue ends); `DeepLink.h` (`tympanicz://` addresses) | step 1 |
| app | `src/app/` | Wiring (`AppContext`, `AppMedia.cpp`) and what the outside world gets: `Tray`, `ItemActions`, `DeepLink`, `MediaRemote` (state and commands for controls outside the window), `MediaTree` (menus for the car), `AndroidMedia` (JNI, Android only), `OtherDevices` (this device as a remote for the user's others, and controlled by them) | step 4 |
| Android | `packaging/android/src/` | Java: `MediaService` and its parts. See "Playing outside the window on Android" | step 4 |

QML:

| Folder | Contents |
|---|---|
| `qml/motion/` | Motion primitives with no app state: `Motion` (singleton: durations, curves), `Wipe`, `Grow`, `Roll`, `Swap` |
| `qml/components/` | Reusable themed controls (buttons, cards, sliders, cover art, glass panel); `Nav` (requests, links, toasts, the item menu), `Popups` (which sheets are open), `ContextMenu`, `StateView` (loading/empty/offline/error, law FB1), `Banner`, `Toast` |
| `qml/desktop/` | Desktop shell: vertical taskbar (dock left/right) with hover peeks, the Stage (the page area plus stations: Now playing south, Search north; the page parks as a snapshot card), the player bar with the desk line, and the Wide docked column |
| `qml/mobile/` | Phone and tablet shell: `BackTrail` (the places gone through, for Back; pages with places of their own have `place` and `show(place)`), bottom dock and More sheet (compact), slim icon taskbar (medium), the two-row mini player, full-screen Now playing, swipe gestures |
| `qml/pages/` | Pages shared by both shells: login, setup, Home, Library (with playlists and collections), Music (My music, Mixes, YouTube, Get music tabs), Downloads, Stats, Settings |
| `qml/pages/settings/` | Settings sections (Account & data, Connections, Playback, Appearance) and the connect cards that Music reuses inline |
| `qml/setup/` | `SetupSheet`: setting up another device with a code; `CodeScanner`: the camera, only loaded where the app can scan |
| `qml/wrapped/` | The yearly wrapped: `WrappedView` (stepping through the cards, saving and sharing), `WrappedCard` and its parts |
| `qml/` root | `Main.qml` picks the shell by screen size / platform |

## Packaging

| Piece | Job |
|---|---|
| `packaging/linux/Packages.cmake` | CPack settings for `.deb` and `.rpm` |
| `packaging/arch/PKGBUILD`, `packaging/nix/package.nix` + `flake.nix` | Arch and Nix packages |
| `packaging/linux/build-repo.sh` | Runs in a distro container, builds that distro's package and its ready repo folder (`apt/`, `rpm/`, `arch/`) |
| `packaging/linux/test-repo.sh` | Installs from that folder in a fresh container and starts the app |
| `.github/workflows/packages.yml` | Runs both scripts for every distro; called by `flatpak.yml`, which puts all repos on GitHub Pages |
| `Casks/`, `bucket/` | Homebrew cask and Scoop manifest, pointing at the latest GitHub release; the folder names are fixed by those tools |

Distro packages build with `TYMPANICZ_SYSTEM_KEYCHAIN=ON` (the distro's QtKeychain and libarchive); everything else
downloads both and links them statically (`cmake/Archive.cmake` for libarchive). A new distro is one entry in the `packages.yml` matrix,
plus a function in both scripts if its package manager is new.

## Comics

`EbookReader` treats each page of a CBZ or CBR as a chapter, so place, sync and progress work as for EPUBs. `ComicBook` unpacks
the file off the main thread into `<AppData>/ebooks/<item>/00001.jpg...`: ZIP through `ZipFile`, RAR through libarchive, told
apart by content. The five comics opened last stay unpacked. The server gets `ebookProgress` and, as Audiobookshelf's own
comic reader does, the page number in `ebookLocation`. `ReaderContent` shows `ComicPages.qml` when `Reader.pages` is not empty.
WebP pages need Qt's image formats module (`qtimageformats`), which every package has to bring.

## Player engine design

Built on Qt Multimedia with **two decks** (two `QMediaPlayer` + `QAudioOutput` pairs).
One deck plays; the other is idle until a transition is needed.

- **Track trims** (skip intro/outro/bad parts, or keep one section): before playback
  reaches a trim start, the idle deck loads the same file, seeks to the trim end,
  and starts; volumes crossfade over the trim's fade length; decks swap.
  With fade length 0 the active deck just seeks.
- **Crossfade between songs** uses the same deck swap.
- **Gapless songs** (`PlayerEngineGapless.cpp`, Music channel, `player/gapless`, on by default, not while a
  crossfade is set). Swapping two `QAudioOutput`s in time is only good to some tens of milliseconds, so here the decoded
  audio is joined instead: each deck's samples go through `QAudioBufferOutput` and `AudioCleanup` to a `PcmOutput`
  (one `QAudioSink` in an audio thread, reading from a short buffer). 20 s before the end the engine asks for the
  next song (`nextWanted`, `AppContext::offerNextSong`, `setNext`) and opens it on the idle deck. It starts about
  0.2 s early, `AudioCleanup` holds its samples back, and when the old file's last one has arrived they go right behind it
  on the same output. `load()` of that song then only switches decks. Files keep their own sample rate where
  the system takes it; two songs with different rates can't share an output and meet within about 0.1 s.
  A backend that can't hand out samples falls back to `QAudioOutput` by itself, without gapless.
- **Even loudness** (`player/evenLoudness`, on by default): `AppContext::ready` picks a gain in dB from the ReplayGain or R128
  tags, which Navidrome reads from the files and sends along (kept in `meta.json` for downloads): the album's
  when the song plays next to another one of its album, else the song's own. The engine multiplies it into the volume,
  never above full, so nothing distorts. A song without tags stays at the level of the one before. Nothing is measured here.
- **Sleep timer** fades the active deck's volume, then pauses.
- **Speed** is `QMediaPlayer::setPlaybackRate`, stored per item.
- **Two channels** (docs/ui/CHANNELS.md). `ChannelMixer` owns two fixed `PlayerEngine`s,
  **Speech** (books, podcasts, read-aloud) and **Music** (`yt:`, `nd:`, ABS `mediaType` music),
  and routes each item by kind. One channel has **focus**: QML's `Player` and `Queue` are re-set
  to the focused engine and its queue on every swap, and the tray, MPRIS, media keys and the cover
  accent follow it. Starting something gives its channel focus; a queue moving on by itself does
  not; when the focused channel empties, focus moves to the other one. **Mode** (`mixer/mode`):
  "one" (starting or playing one channel pauses the other) or "both"; "Play both" switches to both
  for the session. Each channel has its own `PlaybackQueue` (`queue/…` and `musicQueue/…`), its
  own volume (`mixer/volume/…`, the plain factor on the samples; sliders and MPRIS show `volumeLevel`,
  its cube root, so the quiet end gets most of the travel and saved or synced volumes keep their loudness), and music ducks to `mixer/duckLevel` over 400 ms while Speech or
  read-aloud plays. A song that can't be played is skipped (`AppContext::skipUnplayable`), and the queue
  goes back to where it was when nothing in it plays. QML gets `SpeechQueue`, `MusicQueue` and `Mixer`; `App.playList/playNext/
  addToQueue` pick the queue by kind. `crossStart` and `App.itemReplaced` drive the toasts.
- An **equalizer** would go into `CleanupDsp`, on the samples that already pass through `AudioCleanup`.

## Streaming and downloads

Every file of the user's own servers goes through `MediaStore`, also while streaming. The player gets an
address on 127.0.0.1 (with a random secret in it, new at every start) and `RemoteFile` fetches ahead of it:
15 minutes by default (`media/bufferMinutes`), and the next song or file as well. A lost connection is tried
again and again, so playback only stops when the buffer is empty, and goes on by itself. What was streamed
stays in the cache folder (`stream/`, 1 GB, oldest out first). YouTube audio does not go through here.

A download is the same file with the cache path replaced by its place in `media/<key>/`: `track_000.m4b.part`
with holes and the list of pieces in `track_000.m4b.have`, renamed when it is whole. So part of a book is
simply some of its pieces: a time range becomes a byte range through the MP4 or MP3 header, assuming an even
bitrate with a margin on both sides. `meta.json` lists the finished stretches under `parts`. A book that is
partly here plays from both: `localInfo()` gives server addresses with a `path`, and only what is missing is fetched.

A downloaded book can get longer on the server, above all one that is still being made. `DownloadManager::follow` compares
the server's item with `meta.json` whenever the app sees it (opening or playing the book, coming to the front, news from the
computer): the files that are here stay with their chapters, what is new becomes a part that isn't here yet, and
`grew` tells the player. If a file is gone or was replaced there, the download stays as it is.

FFmpeg reads through gaps of up to 8 MB in files with chapter titles instead of asking for the place it wants.
`RemoteFile::planPart` therefore never leaves such a gap, and `PlayerEngine::seek` opens the file again when it
is stuck waiting for the network.

What is done offline is kept on this device until the server has it: progress and listening time (`progress.json`),
bookmarks (`abs/keptBookmarks`), likes and plays (`navidrome.json`), each with the time it really happened.

## Podcasts

Audiobookshelf has no subscriptions per user. A show in its podcast library with `autoDownloadEpisodes` on is a
subscription, for everyone on that server; only admins can add shows or have episodes fetched. `Podcasts::subscribe`
reads the feed through the server, creates the show and asks for its 3 newest episodes. After that the server's own
schedule (hourly by default) finds new ones, also while no app is open. Unsubscribing only turns that off.

The app asks for `recent-episodes` at sign-in, when the server is back and every 30 minutes. New means: unplayed and
on the server for less than 30 days. For shows with "Keep new episodes on this device" (`podcasts/keepNew/<itemId>`,
per device: the time of the last one handled) those are downloaded, each once. While the server fetches episodes the
user asked for, `episode-downloads` is read every 3 seconds; what has left that list has arrived or failed.

Played is `isFinished` in the same progress record books use. `AppContext::setFinished` writes it through
`ProgressSync`, so it works offline; `ProgressSync::place` gives the newest state. An item loaded in the player is
unloaded first, or the next place it saves would undo the mark.

## Discovering music

**Artist page.** `NavidromeSource::openArtist` fills `artist`: albums (`getArtist`), similar artists that are in the
library and a few lines about them (`getArtistInfo2`), top songs (`getTopSongs`) and all their songs, most played first
(`search3`, kept when the artist's id is in the credits). `openArtistOf` goes by the song's artist id, a link by name.

**Autoplay.** While the last song of the music queue plays, `Autoplay` asks `NavidromeSource::similarTo` for 20 more:
`getSimilarSongs`, then random songs of the same genre, then any, at most five by the same artist. They are in the
queue as `auto`, so what the user adds goes before them, and repeat or switching it off (`player/autoplay`) takes them
out. YouTube songs give no hint; the last music server song in the queue counts.

**Weekly new music.** Off until the user enters a ListenBrainz name in the app. That makes an ordinary subscription in
tympanicz-fetch, to `https://listenbrainz.org/user/<name>`. Once a day it looks for a new "Weekly Exploration"
playlist and queues its songs as a job; songs without a sure match are left out instead of waiting for review. The Navidrome
playlist is replaced every week, but only the one the service made itself (its comment says so). Downloaded files stay.
The listening history goes from Navidrome to ListenBrainz, which the user sets up there; neither the app nor fetch sends it.

## Yearly wrapped

Worked out on the device from three sources; nothing goes to anyone.

- **Books and podcasts**: Audiobookshelf's listening sessions (`/api/me/listening-sessions`) have a date, so past years work too.
- **Songs**: a music server only keeps totals. `PlayLog` therefore writes down what each device plays, in
  `<AppData>/plays/<device>-<year>-<month>.json` (plays and seconds per song, seconds per day and hour), synced as `plays/…`.
  Each device only writes its own files. Audiobooks made on a device and never uploaded are in there as well.
- **Songs played before that, or in another app**: for a song added to Navidrome this year, its whole play count is
  this year's. These counts are kept in `plays/server-<account>-<year>.json` whenever the wrapped of the current year is opened, and
  the higher of the two counts wins, so nothing counts twice. They have no dates, so the months and the listening type
  leave them out; the view says so.

A card is laid out at 1080 x 1920 and scaled down on screen, so the saved picture is what was shown. Pictures are made with
`grabToImage`, in the theme's colors. On Android they go to the share sheet through `SharedCards`
(`packaging/android/src/.../share`), a provider that serves only the cache folder `wrapped`.

In December and January, Home points to it until it was opened (`wrapped/seen`); in January "this year" is the last one.

## Continue on another device

`Handoff` writes `<AppData>/queue/speech.json` and `music.json` (place, queue, device name) when something
changes, on pause and every minute while playing. `SyncClient` carries them; the newest place wins. The other
device offers it ("Continue from …") and `Handoff::take` puts the queue in place and plays on. A paused player on
the same item moves along by itself. What plays is never replaced. The same files give "Continue where you left
off" after a restart. No covers in them, since those links carry the music login. At most 300 entries are synced.
Volumes per channel, the mode and ducking sync too; `app/syncVolume` turns the volume off for one device.

## Controlling another device

The phone as a remote for the computer (`OtherDevices`, `RemoteSheet`, `RemotePill`), through the user's own sync server and
its `Relay`. Every device keeps one request open (`POST /api/v1/devices/wait`, answered at the latest after 20 s); the server
answers as soon as there is a command or a change, so a tap arrives at once without polling or an open port on the computer.

- **Who listens:** a computer always, a phone only while the app is on screen (battery). `app/remoteControl`
  (Settings › Account & data, on by default) keeps a device from being shown and controlled.
- **State** (`PUT /api/v1/devices/state`) is what `MediaRemote` tells the lock screen, plus volume and queue. Only changed
  keys are sent. No covers and no errors, since their links carry logins; the phone looks covers up with its own login.
  Both sides count the seconds themselves from the last told position and its age, so clocks may differ.
- **Commands** (`POST /api/v1/devices/command`) are a fixed list, checked again where they arrive: play, pause, next,
  previous, back, forward, switch, seek, volume, jump (queue), item (play this) and take (queue, item and place). They
  are kept until the device says it got them, for ten seconds at most, so a laptop doesn't start to play when it wakes.
- **Moving playback** uses `Handoff::takeOver`: the queue and the exact place, for books too.
- **Memory only:** nothing of this is written to the server's database. A device that is gone leaves the list within
  half a minute. A server from before this answers 404, and the sheet asks for an update.

## Setting up a second device

One device shows a QR code, the other scans it, and the setup goes over in the direction chosen where the code is shown.
So a computer without a camera can send its setup and also get one. It all happens between the two devices.

1. **Code** (`DeviceLink::show`): version and direction, port, a random 128-bit key and this device's addresses at home. New for every
   try, valid for 3 minutes and for one connection. It holds no login.
2. **Finding each other:** the scanning device connects to the addresses in the code. Firewalls (NixOS, Fedora, Windows) often let nobody
   in, so the showing device also sends a small UDP packet to every address of its /24 home networks every 3 seconds; the scanning
   device answers, that answer passes the firewall, and the showing device connects to it instead. TCP port 45873 can be opened
   for networks where neither works, such as Tailscale with a firewall.
3. **Encryption** (`SecretChannel`): both prove that they know the key, then agree on new keys with X25519. A photo of the code
   together with a recording of the traffic is therefore still not enough. HMAC-SHA256 does the rest, because Qt offers no cipher and its TLS differs per platform.
4. **Confirming:** both screens show the other's name and the same four digits. Nothing is sent before both buttons were pressed, so
   someone who scans a photographed code first shows up with another name and number.
5. **What goes over** (`SetupBundle`): settings, themes, mixed playlists and played songs from `LocalDocs`, a short list of other settings, and logins:
   - *Audiobookshelf* replaces the refresh token at every use, so two devices with one login would sign each other out. The giving
     device makes an API key for the new one (admins only; it is listed in Audiobookshelf under Settings > API Keys, and signing out there deletes it). Without
     that the address and name are filled in and the password is typed once.
   - *Sync server*: `POST /api/v1/session` gives the new device a session of its own.
   - *Navidrome* and *Get music* have logins that work on any number of devices.
   - `localhost` in an address becomes the giving device's address.

## Playing outside the window on Android

Android 17 silences apps that play in the background without a foreground service, and says nothing about it.
`MediaService` (Java, type `mediaPlayback`) is that service. It is there while something plays and up to ten
minutes after a pause. C++ owns what plays; Java only owns what Android wants to own:

```
 lock screen, notification, headset, watch, car
        │ MediaSession
 Session  Focus  PlayerNotification  Covers        packaging/android/src (Android's main thread)
        └─ MediaService ─ MediaBridge
                              │ JNI, text and JSON
                         AndroidMedia              src/app (Qt's thread)
                    MediaRemote   MediaTree        portable, tested in tests/test_remote.cpp
```

- **`MediaRemote`** turns the channel in front into one small state map and carries out commands
  (rules: docs/ui/CHANNELS.md §6). It reports changes, not every second.
- **`Focus`** asks Android for the speaker, because Qt doesn't: a phone call pauses and resumes both channels, another
  player or pulled-out headphones pause them. It also keeps the processor and Wi-Fi awake while playing.
- **`MediaTree`** is the menu tree of Android Auto: Continue, Books, Music, Downloads. A picked song brings its
  list as the queue. Playing goes through `AppContext` as always, so progress syncs as always.
- **`Covers`** hands covers to the car as `content://` addresses. Server addresses can carry the login, so
  they never go into the session or a menu.
- **Without a window**: when the car asks for something and the app isn't open, `MediaService` binds `EngineService`,
  a `QtService` that runs the same `main()` with `--no-window` (no QML). Qt can't add a window to that later: opening the
  app restarts it, so playback stops once and the place is kept (`MainActivity`).
- `MediaService` is exported because Android Auto needs it. It shows its menus only to the system and preinstalled apps.
- Calls from C++ go straight to Java. `QNativeInterface::QAndroidApplication::runOnAndroidMainThread` would hold them back
  while the app is in the background.
- No AndroidX: the framework's own `MediaSession` and `MediaBrowserService` do all of this from Android 9 on.

Test on an emulator or spare phone with `tests/android/run.sh APK`, or start the Android workflow by hand with "emulator" ticked.

## Made audiobooks

Title page, contents, copyright page and repeated source addresses are left out first: by Read4U in what it
extracts, by `MadeBook::Text::dropFrontMatter` for the rest. Chapters of more than about an hour are cut into parts of
half an hour (`splitLong`, and `split_long` on the server), because a chapter only plays once all of it is spoken.

A book is made while it is listened to, or chapter by chapter as the user picks them. `AudiobookMaker` first makes
everything up to and including the first real chapter (`MadeBook::firstPart`), then stops; with "Choose chapters" it
makes nothing until the user picks from the list (`MadeChaptersSheet`). Each later chapter is made when `PlayerEngine::progress` shows
the listener close to the end of what is there (ten minutes, or longer when the voice is slow), when playback
arrives there (`PlayerEngine::moreNeeded`: it waits and goes on by itself after `extend()`), or when asked
(`makeMore`). One chapter is made at a time, the listener's book first. While a book is partial it never counts
as finished, and its progress goes to the server with the estimated length of the whole book.

Chapters can be made in any order. `meta.json` keeps `nextChapter` (the last one made + 1), `skipped` (those before it
that are not made) and `wanted` (asked for and not made yet). Skipped chapters are left out when the book plays, and
don't keep it from being finished. The next one is made when the listener gets close to a gap, like at the end. A
chapter that is made into a gap moves everything behind it: `AudiobookMaker::inserted` tells `AppContext::movePlaces`,
which moves the listener's place, the trims and the bookmarks, and `PlayerEngine::extend` keeps the playing file.

Pausing (`pause`) or quitting keeps the finished chapters and `wanted`, so `goOn` continues with the chapter that was
interrupted, also after a restart. Pausing Read4U also keeps the whole sentences spoken so far (`ChapterPart`, the file
`.part-<chapter>` next to the chapters), and only the rest is spoken later. `setVoice` picks one of the voices or
presets (`preset:<name>`) of Read4U for the chapters that aren't made yet (`voice` in `meta.json`). It never starts again by
itself. After a power cut, Read4U takes the finished sentences of the interrupted chapter from its own disk store.

A book made again with another voice is built in `.making-<id>`. The old version plays on until the new one reaches the
listener's place, then takes its folder. `remake` in the old one's `meta.json` says after how many chapters that is, and
that there is something to go on with: stopping, a failure or a restart keep the new version, `goOn` continues it, and
`dropRemake` throws it away. Starting the book from its file once more begins a fresh version.

`ShelfUploader` gives each book its own folder in an Audiobookshelf library through `/api/upload` (never an
existing folder), adds later chapters and covers, and tells the server the chapter list. Once the server has made
an item of the folder, that item and the local book are the same thing: `DownloadManager::serverId` and `localId`
translate, the local files play, and the place is kept under the server's id. `AppContext::wireMadeBooks` connects
all of this.

When more of a book is on the server, an admin's `ShelfUploader` has the server read it at once (it waits
ten seconds by itself), then `linked` or `grown` makes `OtherDevices::tellBooks` publish a new `books` time with this
device's state. Devices whose app is on screen hear `booksChanged` and load their library again.

`BookFolder` lists the books in a folder the user chose, without those that have been made (`source` in `meta.json`).
`ChapterVoice::progress` follows the times Read4U writes for each sentence; `AudiobookMaker` looks once a second.

Until a voice is chosen, it is Read4U where that is installed (`Read4USetup::installed`), else the system's.
Having a book made on another device (the phone asks, the PC or the server makes it): [REMOTE-MAKING.md](REMOTE-MAKING.md).

## Data storage

- **Progress store**: `progress.json` in the app data dir (local records + pending uploads, kept apart per login
  under `others`).
- **SQLite** (`QtSql`) for the library cache, playlists, trims and history: added in step 4.
- **Mixed playlists**: one JSON file each in `<AppData>/mixes/`: `{name, created, songs: [{itemId, title, author, album, duration}]}`.
  Ids are `nd:`, `yt:`, or `want:<artist>|<title>` for an imported song that is not matched yet. Covers are never stored,
  because music server links carry the login token. Synced as `mix/<file>.json`.
- **Downloads** in the app data dir under `media/<itemId>/` (`media/<itemId>_<episodeId>/` for episodes); the queue in `downloads.json`.
- **Lists kept offline**: `offline.json`. **Likes and plays on their way to the music server**: `navidrome.json`.
- **Settings** in `QSettings` (no secrets). Tokens and passwords in the OS keychain through `SecretStore`
  (QtKeychain, fetched by CMake): libsecret/KWallet on Linux, Credential Manager on Windows,
  Keychain on macOS/iOS, Keystore on Android. Keys look like `abs:<server>|<user>`.
  Linux without any secret service falls back to QtKeychain's settings file.
- **Themes** as JSON in `themes/` (built in) and the user data dir (user themes).

## Theme tokens

A theme file is JSON. Current tokens (extend here first):

```
name, mode (light|dark), followSystem (bool), generatedFrom (image the colors came from),
source (link the theme was installed from; written by ThemeInstaller),
colors: background, surface, surfaceAlt, text, textMuted, accent, accentText, border,
        accentAlt, tile, waveDeep, waveMid, waveLight, alert (optional, with fallbacks),
gradient: [color, ...] (brand gradient stops, top to bottom),
background: image (path | file:// | http(s) | imgur page link), fit (cover|tile|center|stretch),
            dim (0..1), paletteFromImage (bool),
effects: windowOpacity (0..1), surfaceOpacity (0..1), blurRadius (0..64), shadow, accentFromCover,
         waves, discCover, wavyProgress, glow (0..1),
         progress (wave|line|segments; falls back to wavyProgress), ring, pixelCovers, flood,
shape: radius, radiusSmall, radiusLarge,
spacing: unit,
font: family, display (titles and taskbar; defaults to family), mono (data; defaults to family), size,
motion: scale (0.25..2), reduce (bool), short (120), medium (240), long (420),  // ms, before scale
        style (glide|signal)
decor: waveZone (header|bar|both|off, default both), stationTitles (bool), peeks (bool),
       band (waves|ticker|off), grid (bool), brackets (bool),
type: preset (tall|round|wide), underscore (bool)   // tall = League Gothic + Sofia, round = system face,
                                                   // wide = Archivo Expanded + Space Mono (Signal, docs/ui/SIGNAL.md)
```

QML reads motion through the `Motion` singleton (`qml/motion/Motion.qml`): `durShort`, `durMedium`,
`durLong` (each `Theme.ms()` of the token), the curves `ease`, `easeIn`, `sweep`, and `reduce`.
`Theme.reduceMotion` is the app setting `ui/reduceMotion` (system|on|off) when it is not "system",
else the theme's `motion.reduce` or the platform setting (GNOME `enable-animations`, Windows client-area
animation; macOS and Android are not read yet).

Bundled fonts (SIL OFL, `fonts/`): Sofia Sans Extra Condensed, League Gothic Condensed, Archivo Expanded and Space Mono, registered in `main.cpp` so every
platform has them. App preference outside themes: `ui/taskbarRight` (QSettings, `App.taskbarRight`).

What the design tokens mean and how screens use them: [design-language.md](design-language.md).

`"followSystem": true` takes colors from the system palette (Qt platform theme; on GNOME that is
the GTK theme via the portal) and re-applies when the desktop theme changes.
`ShellColors` (`src/theme/ShellColors.*`, QML context `ShellColors`) is an app setting, not a theme token
(`ui/shellColors`, `ui/shellColorsFile`): it watches a color file the desktop shell rewrites (Noctalia or
matugen through `packaging/shell-colors/tympanicz.json`, or pywal's `colors.json`) and lays its colors over
the theme's; the theme's design colors and gradient then fall back to the shell's. Its `"theme"` key switches
the whole theme when it changes (so each shell can bring its own look). Formats and setup:
[SHELL-COLORS.md](SHELL-COLORS.md).
`ThemeInstaller` (`src/theme/ThemeInstaller.*`, QML context `ThemeInstaller`) installs a theme from a GitHub or
Gist link into the user theme folder, where it syncs and lists like any other; the link is kept in the file as
`source` for updates. It treats the file as untrusted: GitHub hosts only, size cap, cleaned name and image path,
missing core colors filled in; `ThemeEngine` bounds sizes and opacities. Author guide: [THEMES.md](THEMES.md).
Remote images are downloaded once into `<AppData>/themes/images/` (`ImageCache`).
`ImagePalette` derives colors from an image (unit-tested in `tests/test_theme.cpp`).
`Theme.seeThroughWindow` is an app setting (`ui/seeThroughWindow`, on by default, desktop only): on, the window
backdrop is never more than 90% solid, so the desktop shows through in every theme, and a theme's `windowOpacity` can only make it clearer;
off, the window is solid in every theme. Phones are always solid.
Surfaces get `surfaceOpacity` as alpha, so every panel turns translucent over the background image.

## Server-side companions (`server/`, `tools/`)

Not part of the app build; Python, tested by `.github/workflows/music-server.yml`. Design: [MUSIC_PIPELINE.md](MUSIC_PIPELINE.md).

| Part | Folder | Owns |
|---|---|---|
| tympanicz-fetch | `server/fetch/tympanicz_fetch/` | yt-dlp download service: `api` (HTTP), `store` (SQLite jobs/items/tracks/subscriptions), `worker` (queue, playlist sync, subscriptions), `ytdlp_runner` (presets, tags, covers), `matcher` + `titles` (search matching), `importers` (lists, Spotify), `subsonic` (Navidrome), `weekly` (ListenBrainz's weekly playlist, only when subscribed to), `uploads` (the user's own music files, filed by their tags), `first_run` (logins and libraries on a new server) |
| Whole server | `server/install.sh`, `server/tympanicz.conf`, `server/docker-compose.yml` | Sets up and updates Audiobookshelf, Navidrome, tympanicz-fetch, Read4U, Invidious, tympanicz-sync and, if wanted, Tailscale (`server/tailscale/serve.json`) on one machine. `tympanicz.conf` is what people edit; the script turns it into `.env`. Only its first part (getting git and Docker) differs per distro; everything after that runs in containers, also the nightly YouTube update (`update-youtube.sh`) |
| Read4U on the server | `server/read4u/` | Container that watches the PDF folder and puts audiobooks into the Audiobookshelf library: the beginning first, then each next chapter when the listener gets close (`make_books.py`; `shelf.py` asks Audiobookshelf). Speaks only through the `r4u` program (Read4U's docs/INTEGRATION.md) |
| Spotify export | `tools/spotify-export/` | Standalone script: Spotify Web API or data-download zip -> `tympanicz-import/1` JSON |

## Packaging and releases

- Flatpak manifest: `packaging/flatpak/`. Runtime: `org.kde.Platform`.
- CI: `.github/workflows/build.yml` (compile on Linux/Windows/macOS) and
  `.github/workflows/flatpak.yml` (build Flatpak, publish repo to GitHub Pages).
- `.github/workflows/android.yml` builds an arm64 APK and, on pushes to `main`, attaches it to the rolling `nightly` release.
- iOS packaging lands in step 4.

## Audio cleanup

`AudioCleanup` (exposed as `Player.cleanup`) owns pitch correction and the optional processing path. When an option is on, each deck sends decoded audio to a `QAudioBufferOutput` instead of a `QAudioOutput`. `CleanupDsp` (voice EQ, gate, leveler, silence detection) processes it, and a per-deck `QAudioSink` plays it. Deck volume goes through `PlayerEngine::setDeckVolume`, which covers both paths. When a silence is detected, the active deck plays at up to 2.5× until sound returns.

On Linux `PulseGuard` answers for libpulse when Qt has lost its connection to the sound server: Qt (up to 6.12 at least) asks libpulse about a connection that is gone, which ends the app. It also makes Qt open that connection on the main thread, so it is made again, and then reopens the outputs.
