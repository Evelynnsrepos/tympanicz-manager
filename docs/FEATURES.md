# Features

The master feature list. Tick an item (`[x]`) when it ships.
Grouped by build step; see [ARCHITECTURE.md](ARCHITECTURE.md) for which module owns what.

## Step 1: Foundation
- [x] AGENTS.md, architecture doc, feature list
- [x] Qt 6 / QML app skeleton with basic theme engine
- [x] CI builds for Linux, Windows, macOS
- [x] Flatpak repo on GitHub Pages (`flatpak update` works)
- [x] Packages for apt, dnf, pacman, Nix, Homebrew and Scoop ([INSTALL.md](INSTALL.md))

## Step 2: Core player (Linux desktop first)
- [x] Log in to Audiobookshelf (remembers session)
- [x] Multiple servers and users (switch in Settings)
- [x] Browse libraries; search title/author/series/narrator; sort by title, author, series, recently added
- [x] Browse by author, series (in series order), narrator and genre
- [x] Collections
- [x] Stream audiobooks and podcasts
- [x] Two-way progress sync; "continue listening" and other home shelves
- [x] Offline downloads: queue, storage limit, auto-delete when finished
- [x] Offline progress, synced when back online
- [x] Download part of a book (next hours, chosen chapters) and keep some hours ahead on the device while listening
- [x] Downloads go on by themselves after a lost connection or a restart
- [x] Steady streaming: 15 minutes ahead (adjustable), rides out dropouts, next song ready before it is needed
- [x] Listening time and bookmarks made offline reach the server later, with the right day in the stats
- [x] Playback speed 0.5x to 3x, remembered per book
- [x] Skip forward/back with custom amounts; chapter list
- [x] Sleep timer: fixed time, end of chapter, fade out, +5 min
- [ ] Shake to extend sleep timer (mobile)
- [x] Bookmarks (synced with the server)
- [x] Media keys and desktop media widgets via MPRIS (Linux); player bar
- [x] System tray with controls; keep playing in tray when closed
- [x] Media keys on Windows (global hotkeys) and macOS (Control Center, lock screen, now playing)

## Step 3: Themes and mobile
- [x] Follow system Qt/GTK theme (live), or use a custom theme
- [x] Follow the desktop shell's colors live (Noctalia, matugen, pywal color file; docs/SHELL-COLORS.md)
- [x] Theme files: colors, transparency, blur, fonts, radius, spacing
- [x] Background image from a file or link (Imgur page links work), with fit, blur and dimming
- [x] Generate the whole color scheme from the background image
- [x] Translucent panels over the image
- [x] Slightly see-through window on desktop in every theme, on by default (Settings › Appearance turns it off)
- [x] In-app theme editor with live preview; save, import and export themes
- [x] Install, update and remove themes by pasting a GitHub link ([THEMES.md](THEMES.md))
- [x] Design language ([design-language.md](design-language.md)): Forest theme, wave backdrop, spinning disc mini player, wavy progress
- [ ] Mobile layout from the design sketch: top-bar navigation, 3-column tile grid, splash screen
- [x] Accent color from current cover art
- [x] Light, dark and AMOLED black modes
- [ ] Real desktop blur behind the window (KDE/Wayland compositor protocols)
- [x] Phone layout (bottom navigation, mini player, full-screen player); also used for narrow desktop windows
- [x] Android APK built on every push (nightly release)
- [x] Android: keeps playing and advancing the queue in the background; plain-HTTP (LAN) servers work
- [x] Android: plays on with the screen off (media service), lock screen / notification player, headset buttons, pauses for phone calls
- [x] Android Auto: Continue, Books, Music and Downloads, voice search, progress synced ([INSTALL.md](INSTALL.md#android-auto))
- [ ] Play Store signing
- [ ] Home screen widgets

## Step 4: Replace Spotify and Audible
- [x] EPUB reader: themed, chapters, font size, position remembered, progress % sent to the server
- [x] Comics (CBZ and CBR): swipe, tap or arrow keys to turn pages, zoom, page slider; your page is kept and shared with the Audiobookshelf web reader
- [ ] Comics: two pages side by side, right-to-left reading for manga
- [x] PDF and other ebook formats open in the system viewer
- [x] Read any EPUB aloud with offline system voices (speed, voice, follows chapters, ducks music)
- [x] Music alongside an audiobook, podcast or read-aloud: two channels, own volume each, music ducks under speech
- [x] Turn any EPUB into an offline audiobook (system voice, local Piper neural voice or Read4U studio voice, AAC with chapters, appears in Downloads)
- [x] Turn a PDF ebook into an offline audiobook with Read4U (chapters from the PDF outline; "Make audiobook…" in the item dialog)
- [x] On your own server: drop a PDF, EPUB, Word or text file in a folder and it becomes an audiobook in Audiobookshelf (server/README.md)
- [x] Turn any PDF, EPUB, Word or text file on this device into an audiobook (Create in the sidebar, More > Create audiobook on phones; chapters from headings)
- [x] A book folder on your computer: every PDF, EPUB, Word and text file in it shows up under Create, ready to be made into an audiobook
- [x] Progress of an audiobook inside each chapter: under Create, on the book and in its chapter list
- [x] A downloaded audiobook gets the chapters that are made later: play them right away, download them one by one or all at once
- [x] The chapters of an audiobook as a playlist: which are made, which are on this device; press one to play it (the one you were in goes on where you left off), download or make single ones
- [x] Create shows the same on every device: the audiobooks your computer makes with all their chapters, its book folder, and what your server makes. Have more made, pause and resume from your phone (needs the sync server)
- [x] A chapter made on the computer shows up in the phone's Library right away (needs the sync server; without it, when the app or Library opens)
- [x] Have your PC make an audiobook while you are away with the phone; your server steps in when the PC is off, with a warning and a Stop button (docs/REMOTE-MAKING.md)
- [x] Listen to an audiobook on one device while another one still makes the rest
- [x] Read4U settings (Settings > Read4U and in the audiobook dialog): your usual Read4U setup or one just for Tympanicz, voice, device, cloning
- [x] Made audiobooks remember your place; Downloads shows how far you are
- [x] Audiobooks are made as you listen: introduction and first chapter right away, the next one when you get close, more or all of them ahead of time on request
- [x] Choose which chapters of an audiobook are made, in any order; pause at any time, also in the middle of a chapter, and resume later, also after a restart
- [x] Pause and resume from the phone while your PC or server makes an audiobook, and pick another of your Read4U voices (such as a fast one) for the rest
- [x] Read4U presets for audiobooks (best, fast, your own): choose one per book, make them on the PC or from the phone
- [x] Limit how busy audiobooks keep the graphics card, also while one is being made
- [x] Stop an audiobook that is being made again in another voice and go on later; the old version stays until then
- [x] Read-along text for made audiobooks: the sentence being read is lit, tap one to go there; also on your other devices and offline (docs/READ-ALONG.md)
- [ ] Read-along text for other audiobooks (needs speech recognition)
- [x] Cover for made audiobooks: from the PDF or the library ebook, pasted from the clipboard, or an image file
- [x] Made audiobooks go on Audiobookshelf by themselves, each in its own folder; later chapters, covers and your place follow (can be turned off, library selectable)
- [ ] Live read-aloud with Piper voices; Piper bundled in the Flatpak
- [ ] Built-in PDF viewer; reading position shared with the ABS web reader (EPUB CFI)
- [x] Play queue: play next, add to queue, reorder, play all / shuffle a library or series
- [x] Continue on another device: the queue, the place and the volume follow through your own sync server
- [x] Set up your phone from the computer or the other way round with one QR code: all server logins, settings, themes and playlists
- [x] One login: the sync server keeps your logins for Audiobookshelf, Navidrome and Get music, encrypted, and signs a new device in to all of them
- [x] Accounts on Audiobookshelf and Navidrome made by themselves for whoever gets an invite code
- [x] Paste buttons next to the server, login and token fields
- [x] Your phone as a remote for the computer: play, pause, seek, volume, queue, and moving what plays from one to the other, through your own sync server
- [x] Continue where you left off after a restart, with the whole queue
- [x] Playlists (synced with the server): create, add, remove, play, shuffle
- [x] Music: album and artist browsing (Albums tab, artists grouped with authors)
- [x] Mixed playlists (Music › Mixes): music server and YouTube songs in one list; reorder, shuffle, undo, synced to your own server
- [x] Import playlists from Spotify's data download; each song plays from your music server or YouTube
- [x] Songs that can't be played are skipped
- [x] Shuffle, repeat one, repeat all
- [x] Crossfade between songs (0 to 12 s, only when something is queued next)
- [x] Gapless playback: the next song is opened early and joined to the last sample of the one before
- [x] Even loudness from the ReplayGain / R128 tags (album or song level)
- [x] Audio cleanup for audiobooks: clearer voice EQ, volume leveler, hum/hiss reduction, speed through silences
- [x] Speed changes keep the pitch (Qt 6.10+ builds)
- [ ] Full user equalizer
- [ ] Smart playlists (recently added, most played, ...)
- [x] Suggestions from your own listening history (on device, no cloud)
- [x] Podcasts: find by name or feed link, subscribe, the server fetches new episodes by itself, "New episodes" on Home, older episodes on request
- [x] Keep a podcast's new episodes on this device (switch per show)
- [x] Mark episodes as played and books as finished, or take it back; also offline
- [x] Listening stats: total, today, streak, last 7 days, most listened
- [x] Yearly wrapped: your minutes, top books, podcasts, songs and artists, months, streaks and listening type as cards to save, copy or share (Android), and your top songs as a playlist
- [x] Lyrics where available (synced from LRCLIB, tap a line to jump)
- [x] **Track trims**: mark parts to skip (intro, outro, bad parts) or one part to keep; auto-skipped every play with optional crossfade; timeline editor with preview; works for books, podcasts and songs
- [ ] Track trims: waveform view; sync across devices
- [x] YouTube Music as an optional source: search, play, queue (through an Invidious instance; unofficial, may break)
- [ ] YouTube Music account library / playlists (needs Google sign-in, not possible without an official API)
- [ ] Windows, macOS, iOS packaging; CarPlay

## Own music server (see [MUSIC_PIPELINE.md](MUSIC_PIPELINE.md))
- [x] Navidrome / Subsonic music: albums, playlists, search, stream (optional AAC transcode), play counts
- [x] Download songs, albums and playlists from the music server for offline play
- [x] tympanicz-fetch service: YouTube links, playlists, channels and searches downloaded with yt-dlp (Opus, M4A or MP3), tagged, square covers, no duplicates
- [x] "Get music" page: paste box, presets, live queue, cancel/retry, SponsorBlock non-music cut
- [x] Playlist list import (.txt/.csv) and followed playlists/channels (auto-fetch new songs)
- [x] Spotify export script (Web API or data download) + import with matching and a review list
- [x] Navidrome playlists created from YouTube playlists, lists and Spotify imports
- [x] One script that sets up and updates the whole server (Audiobookshelf, Navidrome, downloader, Invidious, sync)
- [x] Drag audiobooks, PDFs, ebooks, music or whole folders onto the window: sorted, checked by you, then uploaded to Audiobookshelf or the music server (+ in Library and Music does the same)
- [x] "Keep offline" for playlists, albums and liked songs: new songs are downloaded by themselves
- [x] Artist pages: albums, top songs, similar artists in your library
- [x] When the music queue ends, similar songs from your library go on (Settings › Playback turns it off)
- [x] Weekly new music from ListenBrainz, off until you turn it on (Get music › New music every week)
- [x] Liked songs (stars in Navidrome), also offline; plays count with the time they happened

## Later / nice to have
- [ ] Chromecast / DLNA casting
- [ ] Last.fm scrobbling
- [ ] Share themes as a link or QR code
