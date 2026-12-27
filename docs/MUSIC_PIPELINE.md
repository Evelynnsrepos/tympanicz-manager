# Music pipeline

How Tympanicz gets music onto your own server and into the app:
YouTube downloads through yt-dlp, a Spotify export script, and a music server
with optional download to phones. Audio cleanup and pitch-preserving speed are covered separately.

**Status (2026-11-30):** approved and built. Decisions: Navidrome runs next to ABS
(Evelynn's is at `http://192.168.178.60:4533`); Opus, M4A and MP3 presets all work, Opus is
the default. Setup: [server/README.md](../server/README.md). Differences from the first draft:
the app polls `GET /jobs` every 2 s instead of a `/events` stream, the job queue and scheduler
live in `store.py` + `worker.py`, and "keep this playlist offline" is still open.

## Goals

1. Paste a YouTube / YouTube Music link (song, playlist, channel) or a search,
   and get properly tagged audio files on your server. Stacher 7 style queue.
2. Import a list of playlists (text/CSV file of links or "Artist - Title" lines).
3. A separate script pulls your Spotify playlists and liked songs and recreates
   them in Tympanicz, finding each song on YouTube.
4. The music lives on your own server, streams to every device, and any song,
   album or playlist can be downloaded to a phone for offline play.

## The big decision: which server holds the music

Audiobookshelf's music support is experimental: no real artist/album browsing on the
server side, weak tag handling, no transcoding for mobile data.

| Option | Work | Result |
|---|---|---|
| A. ABS music library only | Least | Works today, but music stays second-class |
| **B. Navidrome next to ABS (recommended)** | Small | Mature music server, same folder of files, standard Subsonic API, transcoding, playlists, play counts |
| C. Write our own music server | Large | Full control, but months of work that Navidrome already did |

**Recommendation: B.** Navidrome is a small open-source server (one Docker container)
that reads a music folder and speaks the Subsonic API. Tympanicz talks to ABS for books
and podcasts and to Navidrome for music, behind one login screen. We only write the
part nobody else has: the downloader service ("tympanicz-fetch").

If you'd rather keep a single server, option A still works with the same downloader:
it just writes into the ABS music library folder instead. The app side is the same
download queue either way.

```
 Tympanicz app (desktop / phone)
   │ books, podcasts         │ music                 │ "Get music" jobs
   ▼                         ▼                       ▼
 Audiobookshelf          Navidrome             tympanicz-fetch (new, Python)
   │                         │ scans                 │ yt-dlp + ffmpeg, writes files,
   │                         ▼                       │ creates playlists via Subsonic API
   └──────────────── /music folder on your server ◄──┘
```

Everything runs from one `docker-compose.yml` on the machine that already runs ABS.

## Part 1: tympanicz-fetch (yt-dlp downloader service)

Why a service and not the app: phones can't run yt-dlp (iOS not at all), and downloads
should keep going while the phone is off. The desktop app could also run yt-dlp locally
later, but the server version comes first because it serves every device.

Small Python service (`server/fetch/`), with yt-dlp and ffmpeg in its container.

**Jobs.** A job is one link or search. Playlists and channels expand into one item per song.
Each item has a state: queued, downloading (with %), tagging, done, skipped (already have it),
failed (with reason, retry button).

**Ideas taken from Stacher 7:**
- Paste anything: video, playlist, channel, YouTube Music album, or a plain search.
- Presets instead of raw options: "Best audio (Opus)", "Compatible (M4A/AAC)", "MP3 320".
- A live queue with progress, speed and ETA, pause/cancel/retry per item.
- Download archive (yt-dlp `--download-archive`) so nothing is fetched twice.
- **Subscriptions**: follow a playlist or channel; new songs are pulled on a schedule
  (e.g. every 6 h).
- Advanced options folded away: SponsorBlock "remove non-music sections",
  cookies file for age-restricted videos, rate limit.

**Tagging and files.**
- yt-dlp `--embed-metadata --embed-thumbnail` (square-cropped cover), then clean-up:
  YouTube Music gives proper artist/album/track; plain videos get "Artist - Title"
  parsed from the title, with junk like "(Official Video)" stripped.
- Layout: `/music/<Artist>/<Album or Singles>/<NN - Title>.<ext>`.
- Default format: Opus is the best quality per size. iOS plays Opus poorly, so the
  phone app asks Navidrome to transcode to AAC on the fly. Then Opus stays on disk.

**Playlists.** When a job comes from a playlist (YouTube or Spotify), the service creates
or updates a matching playlist on Navidrome (Subsonic `createPlaylist` / `updatePlaylist`),
or on ABS in option A.

**Playlist list import.** Upload a `.txt` / `.csv` where each line is either a link or
`Artist - Title`. Optional `#playlist: Name` lines group the following lines into a playlist.
Search lines are resolved with YouTube Music search (best "song" match, duration check).

**API** (all JSON, token in a header; the token is set in the compose file):

| Call | Does |
|---|---|
| `POST /jobs` | `{url | query | lines[], preset, playlistName?}` → job id |
| `GET /jobs`, `GET /jobs/{id}` | queue and per-item state |
| `POST /jobs/{id}/cancel`, `/retry` | control |
| `GET/POST/DELETE /subscriptions` | followed playlists/channels |
| `POST /import/spotify` | upload the Spotify export file (Part 2) |
| `POST /upload?name=<file name>` | the body is one of the user's own music files; filed as `<Artist>/<Album>/<file name>` by its tags, never over an existing file. `GET /upload` lists the types |
| `POST /scan` | Navidrome looks for new songs |
| `GET /events` | server-sent events for live progress |

Modules: `api.py` (HTTP), `jobs.py` (queue + state in SQLite), `ytdlp_runner.py`,
`tagger.py`, `matcher.py` (search → best match), `playlists.py` (Subsonic/ABS calls),
`scheduler.py` (subscriptions). Each well under 600 lines, header comment on line 1.
Unit tests for the title parser and the matcher.

## Part 2: Spotify export script

Separate from the app, as asked: `tools/spotify-export/spotify_export.py`.
It only reads your data and writes one JSON file; it never downloads audio.

Two ways in, the script accepts either:
1. **Spotify Web API** (best): you create a free app at developer.spotify.com, paste its
   client id, log in once in the browser (PKCE, no secret stored). Reads all your
   playlists, liked songs and saved albums, with ISRC codes and durations.
2. **Spotify privacy data download** (no developer account): Spotify account page →
   Privacy → "Download your data". Takes a few days to arrive; the script reads the
   `Playlist*.json` and `YourLibrary.json` from that zip. Has no ISRC/duration,
   so matching is a bit weaker.

Output, a portable format the fetch service imports:

```json
{ "format": "tympanicz-import/1", "source": "spotify",
  "playlists": [ { "name": "Liked Songs", "tracks": [
      { "title": "...", "artists": ["..."], "album": "...", "durationMs": 215000, "isrc": "..." } ] } ] }
```

**Matching on import** (`matcher.py`): search YouTube Music for "artist title", score the
top results by title/artist similarity, duration within ±5 s, and "song" type over
video uploads. Above a confidence threshold it downloads; below it the track goes to
a **review list** in the app ("we found these, is this right?") instead of guessing.
Already-owned songs (same ISRC or same artist+title in the library) are linked, not re-downloaded.

## Part 3: App side (Tympanicz)

New pieces, following ARCHITECTURE.md (they'll be added there when building starts):

| Where | What |
|---|---|
| `src/sources/SubsonicSource` | Navidrome client: artists, albums, songs, playlists, search, stream URLs (with transcode for mobile), star/like, scrobble play counts |
| `src/sources/FetchClient` | tympanicz-fetch API client: jobs, live progress, subscriptions, review list |
| `src/downloads/` | Reused as is: download a song, album or playlist to the device. Setting: "Download over Wi-Fi only" |
| `qml/pages/GetMusicPage.qml` | Stacher-style page: paste box, preset picker, queue with progress, subscriptions tab, Spotify import, review list |
| Settings | Music server (Navidrome URL + login, or "use Audiobookshelf"), fetch service URL + token |

Music from Navidrome shows up in the existing Albums/Artists/Playlists views, so the
player, queue, crossfade, trims and lyrics work on it unchanged. Offline download on
mobile is optional per item and per playlist ("keep this playlist offline" auto-downloads
new songs added to it).

## Build order

1. `server/docker-compose.yml`: ABS + Navidrome + fetch sharing `/music`. Setup doc.
2. `SubsonicSource` in the app: browse, stream, playlists, offline download.
   Useful on its own with any existing music collection.
3. tympanicz-fetch: single links and playlists, tagging, archive, playlist creation.
4. "Get music" page in the app (queue, presets, live progress).
5. Playlist-list import and subscriptions.
6. Spotify export script + import with matching and the review list.

## Legal and terms (short)

- **yt-dlp / YouTube:** downloading breaks YouTube's Terms of Service, and the songs are
  copyrighted. Keeping the server private for your own listening is the low-risk use;
  never expose the music folder or fetch service publicly or share downloads.
  YouTube changes things often, so the container updates yt-dlp on every start.
- **Spotify:** reading your own playlists through the Web API is allowed for personal
  apps, but Spotify's developer terms restrict copying their data into other services,
  so this stays a personal script and is not shipped inside the app. The privacy data
  download route avoids the API terms entirely.
- Neither part is suitable for app-store builds as is: the app only talks to *your*
  fetch service, and the store builds can hide the "Get music" page if needed.

## Questions for you

1. Navidrome next to ABS (recommended), or keep everything in Audiobookshelf?
2. Where does the server run (same machine as ABS, a NAS, a VPS)? This decides the
   compose file and whether it needs to be reachable outside your home network.
3. File format on disk: Opus (best quality, transcoded for iPhone) or M4A/AAC
   (plays everywhere without transcoding)?
