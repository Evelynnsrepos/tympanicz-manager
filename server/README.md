# Music server setup

Tympanicz plays music from **Navidrome** and fills it with **tympanicz-fetch**, a small
downloader service that runs yt-dlp on your server. Design notes: [docs/MUSIC_PIPELINE.md](../docs/MUSIC_PIPELINE.md).

> Downloading from YouTube breaks YouTube's Terms of Service and the songs are copyrighted.
> Keep this for your own listening on your home network; don't expose port 8765 to the internet.

## 1. Navidrome

Already running? Note the folder it reads music from (its `MusicFolder` / the `/music` volume).
Otherwise see <https://www.navidrome.org/docs/installation/>.

## 2. tympanicz-fetch

On the machine that has the music folder (needs Docker):

```sh
git clone https://github.com/Evelynnsrepos/tympanicz-manager
cd tympanicz-manager/server
cp .env.example .env
nano .env          # set FETCH_TOKEN, MUSIC_FOLDER, Navidrome login, PUID/PGID
docker compose up -d --build
curl http://localhost:8765/health    # {"ok": true}
```

Downloads land in `MUSIC_FOLDER/<Artist>/<Album or Singles>/<Title>.<ext>`, tagged and with a
square cover. When a batch finishes, the service asks Navidrome to rescan and creates or extends
playlists (YouTube playlists keep their name; lists and Spotify imports use theirs).

Without Docker: `pip install -r fetch/requirements.txt`, install ffmpeg and [Deno](https://deno.com)
(yt-dlp needs a JavaScript runtime for YouTube), then run `python -m tympanicz_fetch` inside `fetch/`
with the same variables as in `.env.example` plus `MUSIC_DIR` and `DATA_DIR`.

Audiobookshelf can show the same files too: add a music library pointing at the same folder.

## 3. In the app

Settings → Music server: Navidrome URL + login, and the fetch service URL
(`http://<server>:8765`) + `FETCH_TOKEN`. Then use **Get music**.

## Formats

| Preset | File | Notes |
|---|---|---|
| `opus` (default) | `.opus` | Best quality per size, YouTube's native audio, no re-encode. Navidrome transcodes it for iPhones. |
| `m4a` | `.m4a` | AAC, plays everywhere without transcoding. Usually no re-encode either. |
| `mp3` | `.mp3` | 320 kbps re-encode, for old players. |

## Age-restricted videos

Export your YouTube cookies (e.g. with a "cookies.txt" browser extension) to
`server/fetch-data/cookies.txt`. Optional.

## Spotify

See [tools/spotify-export](../tools/spotify-export/README.md).

## API (for the app or scripts)

All routes except `/health` need `Authorization: Bearer <FETCH_TOKEN>`.

| Call | Body / result |
|---|---|
| `GET /presets` | available formats |
| `POST /jobs` | `{url}` (song, playlist, channel, album) or `{query}` (a search or "Artist - Title") or `{text}` (a whole list, see below), plus optional `preset`, `playlistName`, `cutNonMusic` (SponsorBlock) → `{id}` |
| `GET /jobs`, `GET /jobs/{id}` | queue with per-song state and progress |
| `POST /jobs/{id}/cancel`, `/retry` | |
| `GET /review` | searches that weren't a confident match, with up to 5 candidates |
| `POST /items/{id}/choose` `{videoId}`, `POST /items/{id}/skip` | answer a review |
| `GET/POST /subscriptions`, `DELETE /subscriptions/{id}` | follow a playlist/channel: `{url, preset?, playlistName?, intervalHours?}` |
| `POST /import/spotify` | `{export: <spotify-export.json>, preset?}` |

### Playlist list files

One entry per line, `.txt` or `.csv`:

```
# comments start with #
#playlist: Gym
https://music.youtube.com/watch?v=...
Muse - Uprising
Daft Punk,Around the World
Justice,D.A.N.C.E.,Party        <- CSV third column = playlist
```

Lines without a link are searched on YouTube; the best match by title, artist and length is
downloaded, unclear ones wait in the review list.
