# Privacy policy (draft)

> Draft for the Tympanicz app. Written to match the GDPR (DSGVO). Have it checked before
> publishing it in an app store, and fill in the contact block.

**Contact (controller for this policy):** _name, postal address, email_ (required in the EU;
for Germany also link the Impressum).

## Short version

Tympanicz has no central server. The project does not collect, receive or store any data about
you. Everything the app knows stays on your device, or on servers that **you** chose and run
(your Audiobookshelf server, your Navidrome server, and later your own Tympanicz sync server).
There is no tracking, no analytics, no ads and no crash reporting.

## What the app stores on your device

| Data | Where | Why |
|---|---|---|
| Server address and username for each login | app settings | to reconnect |
| Login tokens and passwords | your system keychain (GNOME Keyring/KWallet, Windows Credential Manager, macOS/iOS Keychain; on Android the app's private storage, excluded from cloud backup) | to stay signed in without storing them in plain text |
| Settings, themes, background images, trims, playback speed, mixed playlists | app settings and app data folder | your preferences |
| Listening progress, listening times, bookmarks, likes and song plays waiting to be uploaded | app data folder and settings | so nothing you do offline is lost |
| Which songs you played, how often, and how long you listened per day and hour | app data folder | your yearly wrapped |
| Audio streamed lately from your own servers (up to 1 GB) | cache folder | steady playback on a bad connection |
| Covers shown on the lock screen and in the car (Android) | cache folder | so other parts of Android can show them |
| Downloaded books, music and ebooks | app data folder | offline playback |

The camera (Android) is only used while you scan a setup code. The pictures are not kept.

Signing out removes that login's token from the keychain. Uninstalling the app (and, on desktop,
deleting its settings and data folders) removes everything else.

## What leaves your device, and to whom

| Recipient | When | What is sent |
|---|---|---|
| Your Audiobookshelf server | always, when signed in | login, playback sessions (also those from offline listening, with date, time and length), progress, bookmarks, device name |
| Your Audiobookshelf server | when you make an audiobook, unless you turn it off under Create | the audiobook: audio, its text, cover, title, author, chapter names |
| Your Audiobookshelf server | when you have an audiobook made on another device | tags on the ebook with the state of the work and the names of the Read4U voices and presets (server only), and the PDF or ebook file if you pick one from this device |
| Your Audiobookshelf server | when you add files to your library | the files you confirm in the "Add files" sheet, their title and author |
| Your Get music service (tympanicz-fetch) | when you add music files | the files you confirm in the "Add files" sheet |
| Your Navidrome server | if you add one | login, what you play and when (also what you played offline), liked songs, searches (also for songs of an imported playlist) |
| Your Audiobookshelf server | when you look for a podcast, subscribe or fetch an episode | your search words or the feed's address, and your country setting. Your server passes the search on to Apple's podcast directory, and fetches feeds, covers and episodes from each podcast's own host |
| Deezer and ListenBrainz, **from your Navidrome server** | when you open an artist page, and when autoplay looks for similar songs | the artist or song; your server's IP address. Navidrome does this by default; `ND_ENABLEEXTERNALSERVICES=false` there stops it. Autoplay can be turned off under Settings › Playback |
| ListenBrainz (api.listenbrainz.org), **from your Get music service** | only after you turn on "Weekly new music", once a day | your ListenBrainz name; your server's IP address. For its suggestions you also connect Navidrome to ListenBrainz, which then gets every song you play. Listening history and playlists there are public |
| LRCLIB (lrclib.net) | when lyrics are shown | track title, artist, album, duration; your IP address |
| The Invidious instance you entered | when you search or play YouTube songs, open a playlist with YouTube songs, or import playlists | search terms (for an import: artist and title of songs your music server doesn't have), video ids; your IP address |
| Any image link you set as a theme background, or that a theme you installed uses | once, when set | a normal download request; your IP address |
| GitHub (raw.githubusercontent.com, gist.githubusercontent.com) | when you install or update a theme from a link | a normal download request for that theme and its image; your IP address |
| Your other device | when you set it up with a code, after you confirmed it on both | your server addresses and logins, settings, themes, mixed playlists and played songs, encrypted, directly inside your own network. While a code from this device is open, a small packet without any data about you goes to each address of your home network to find the other device |
| Your own sync server | only if you link one | see "Tympanicz accounts" below |

The yearly wrapped is worked out on your device. Its pictures only go where you save or share them.

A Spotify data file you import is read on your device only. Tympanicz never contacts Spotify; the
"Open privacy page" button opens Spotify's site in your browser.

The operators of these services decide what they log. Their own privacy policies apply. The
servers you run yourself are under your control; for them you are the controller.

## Tympanicz accounts

A Tympanicz profile is created on your device. Its data never goes to the project. You can link
it to a sync server that you or someone you trust hosts. Before linking, the app lists what will
be uploaded: username, profile name and id, themes, mixed playlists, the songs you played (for the yearly wrapped), trims, playback speeds, audio cleanup
choices, skip, crossfade, gapless and loudness settings, volumes, reading positions, what you are playing with its place, queue and the
name of the device, the Invidious address, and, if you have audiobooks made on your computer, its name, when it was
last on, the names of its Read4U voices and presets, and the titles and progress of the requested books until they are finished or removed. If you make audiobooks,
also their titles, authors, chapter names and progress until you remove them, and the names of the book files in your book folder (not where it is). So that your devices
can control each other, the server also holds what each one plays right now, its place, queue, volume, device name and when it last put a made audiobook on your server, in memory only and
for at most half a minute after that device leaves; you can turn this off per device. Your logins for Audiobookshelf, Navidrome and Get music are
uploaded too, encrypted with a key that your device makes from your sync password. If the server is set up to, it also makes accounts with the same
name and password for you on its Audiobookshelf and Navidrome. The server
stores a salted hash of your password, never the password. Whoever runs that server is the
controller for that data. In Settings you can export the server data, or delete the account on
the server, at any time.

## Your rights

You have the right to access, correct, delete, restrict and port your data, to object, and to
complain to a data protection authority (Art. 15 to 21 and 77 GDPR). Because the project holds
no data about you, requests about a server go to whoever runs that server. In Settings, "Export
my data" saves everything the app stores as one file, and "Delete all my data" erases it.

## Changes

Changes to this policy are listed in the repository history of `docs/PRIVACY.md`.
