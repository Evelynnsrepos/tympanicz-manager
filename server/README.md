# Self-hosted servers

Everything Tympanicz plays from, on your own machine. The first part sets it all up in one go; the
rest describes the two services made for Tympanicz, for running them on their own.

## Everything at once

`install.sh` sets up Audiobookshelf (audiobooks, podcasts, ebooks), Navidrome (music), the music
downloader, Read4U (makes audiobooks of PDFs), Invidious (YouTube) and the sync server. It works on any Linux distro:
everything runs in Docker, and the script installs Docker by itself where it knows the package manager (apt, dnf,
yum, pacman, zypper, apk). Anywhere else, and on systems that only change by a rebuild such as NixOS or Fedora
Silverblue, set up Docker with its compose plugin, git, curl and bash first. No distro yet? Debian 13 is a calm choice.

You need a 64-bit machine (x86 or ARM) with 8 GB of memory and 40 GB of disk, plus room for your
books and music. **Keep it at home if you can:** YouTube often blocks the addresses of rented servers
("Sign in to confirm you're not a bot"), and then neither downloads nor Invidious work.

1. Give the server a fixed address in your router (on a FRITZ!Box: Home Network > Network > edit the
   device > always assign the same IPv4 address). The app remembers that address.
2. On the server, make a folder for the script and its settings:

   ```sh
   mkdir tympanicz
   ```

   Go into it:

   ```sh
   cd tympanicz
   ```

   Download the script `install.sh` and the settings file `tympanicz.conf` into it:

   ```sh
   curl -fsSL --remote-name-all https://raw.githubusercontent.com/Evelynnsrepos/tympanicz-manager/main/server/{install.sh,tympanicz.conf}
   ```

3. Open the settings:

   ```sh
   nano tympanicz.conf
   ```

   Fill in your username, password and the server's address,
   and where your music, books, podcasts and PDFs are. Folders you already have can stay where they are.
   Every line is explained in the file, and it works with nothing changed too. Save with Ctrl+O and Enter, and close
   nano with Ctrl+X. Any other text editor works as well.
4. Run the script. `sudo` gives it the administrator rights it needs to install Docker and the services:

   ```sh
   sudo bash install.sh
   ```

   At the end it prints the address of each service, the token and the invite code. Enter them in Tympanicz
   under Settings > Connections and Settings > Account & data.

Run the same script again to update everything, or after a change in `tympanicz.conf`. It keeps your data. The parts that talk to
YouTube also update themselves every night at 04:30, because YouTube changes often.

| What | Where |
|---|---|
| Your files, unless you chose other folders | `/srv/tympanicz/audiobooks/<Author>/<Title>/`, `podcasts/`, `music/`, `pdfs/` |
| Databases and settings | `/srv/tympanicz/data` |
| Passwords, address, folders | your `tympanicz.conf`; what the script made of it: `/opt/tympanicz-manager/server/.env` |
| Logs | `cd /opt/tympanicz-manager/server && sudo docker compose logs -f` |

If you change your password later, change it in Audiobookshelf and in Navidrome, then in `tympanicz.conf`, and run
the script again: the music downloader and Read4U sign in with it.

### Audiobooks from PDFs

Put a PDF, EPUB, Word, HTML or text file in the PDF folder. Read4U reads it aloud into an audiobook with
chapters, which then shows up in Audiobookshelf by itself. Put the file in a folder named after the author
(`pdfs/<Author>/<file>`) if the file doesn't say who wrote it. Your file stays where it is.

Everything up to the first real chapter is made first, and the book appears. The next chapters follow while you listen,
so that an hour is always ready ahead of you (it follows the login in `tympanicz.conf`). If you already have the book
open, open it again to see the new chapters. Set `READ4U_WHOLE_BOOK=yes` to get whole books right away; on a
4-core server without a graphics card, English takes about half as long as the finished book plays. The first book
also downloads the voice. A scan without text can't be read.

To see what it is doing, go to the folder of the services:

```sh
cd /opt/tympanicz-manager/server
```

Then follow Read4U's messages. Ctrl+C stops showing them; Read4U goes on:

```sh
sudo docker compose logs -f read4u
```

In the app you can also have an ebook from your library made here: "Make audiobook…", then "Make it on: My server".
The server also steps in when you asked your PC and that is off. The app warns you then and has a button that stops it.
You can pause it, resume it and pick another voice for the rest, also from the phone.

The voices to pick from are the ones set up in Read4U on this server. To have the ones from your computer here, copy
your `~/.config/read4u` folder to `read4u/.config/` in the data folder (`DATA_FOLDER` in `tympanicz.conf`). Voices
that use Kokoro or Pocket work here; others don't show up.

A graphics card makes this much faster. `READ4U_GRAPHICS_CARD` in `tympanicz.conf` says which one to use. `auto` takes an NVIDIA
card if its driver and the [NVIDIA Container Toolkit](https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/install-guide.html)
are installed. For an AMD card write `amd`. Run the script again after a change. Without a card the processor does it.

### Security

What the script does by itself:

- The pages are only reachable in your home network, and each one asks for a login, except the YouTube one (Invidious).
  They are not on the network before your login exists.
- Every service runs in its own container, without rights it doesn't need. Those that handle your files run as your
  user and can only write in their own folders. Services that don't work together can't reach each other by name.
- Tokens and keys are random. The databases and the file with your password can only be read by root.

What only you can do, most important first:

1. **Never forward these ports in your router.** For the way in from outside use Tailscale, as below.
2. **Use a password you have nowhere else.** The pages speak plain http, so somebody in your home network could read it.
   If guests or smart devices share your network, set `HOME_NETWORK=no` in `tympanicz.conf`, run the script again
   and use Tailscale at home too: then everything is encrypted, and nothing else in the network sees the pages.
3. **Keep it up to date.** Run the script again every month or so, and turn on your distro's automatic security updates.
4. **Sign in to the server with an SSH key** (`ssh-copy-id <user>@<server>` on your computer), and once that works,
   set `PasswordAuthentication no` in `/etc/ssh/sshd_config`.
5. **Make backups**, as below, and keep one away from the server.

The nightly update may control Docker, which is as powerful as root. It therefore has no network and no open port.

### Away from home

Don't open these ports in your router: they speak plain http, and the app refuses that outside your home
network. [Tailscale](https://tailscale.com) (free for personal use) gives your own devices a private https address instead.

1. Set `TAILSCALE=yes` in `tympanicz.conf` and run `sudo bash install.sh` again.
2. The script shows a link. Open it in a browser on any device and sign in or make an account, and it goes on by itself.
3. On Tailscale's [DNS page](https://login.tailscale.com/admin/dns), turn on MagicDNS and HTTPS Certificates. Run the script
   once more if it asked for that: it then prints the addresses.
4. Install the Tailscale app on your phone and computer and sign in with the same account.
5. On Tailscale's [Machines page](https://login.tailscale.com/admin/machines), open the menu of `tympanicz` and choose
   Disable key expiry. Otherwise it signs out after some months, and you run the script again to sign in.

The addresses are `https://tympanicz.<tailnet>.ts.net` with these ports: Audiobookshelf 23378, Navidrome 14533,
Get music 18765, YouTube 13000, sync 18787. They work at home too, so you can use only these and set `HOME_NETWORK=no`.
Tailscale runs in its own container: your devices reach the five services through it, not the rest of the server.
Its certificates put the name `tympanicz.<tailnet>.ts.net` in a public list, but nobody outside can open it.

On a rented server this is the only way in: the script opens nothing to the internet there.

### Backup

1. Go to the folder of the services:

   ```sh
   cd /opt/tympanicz-manager/server
   ```

2. Stop them, so that nothing changes during the backup:

   ```sh
   sudo docker compose stop
   ```

3. Pack the settings and databases into one file, `/root/tympanicz-<date>.tar.gz`:

   ```sh
   sudo sh -c 'umask 077; tar czf /root/tympanicz-$(date +%F).tar.gz .env -C /srv/tympanicz data'
   ```

   `umask 077` lets only root read the file, `tar czf` packs and compresses, and `$(date +%F)` puts today's date in
   its name. If you changed `DATA_FOLDER` in `tympanicz.conf`, put the folder it is in instead of `/srv/tympanicz` and its own
   name instead of `data`.

4. Start the services again:

   ```sh
   sudo docker compose start
   ```

Copy that file to another machine. It has your password in it. Books and music are not in it.

### Moving from another machine

1. Copy your files into the folders above.
2. See which user and group number you have on the server (`uid` and `gid`):

   ```sh
   id
   ```

3. Make the files yours, so that the services can use them. Put your own numbers in if they aren't 1000:

   ```sh
   sudo chown -R 1000:1000 /srv/tympanicz/{audiobooks,podcasts,music}
   ```

4. Scan the libraries in Audiobookshelf and Navidrome.

To keep your sync account, stop the old
sync server and copy its `tympanicz-sync.sqlite` to `/srv/tympanicz/data/sync/` while the new one is stopped.
Listening progress in Audiobookshelf and playlists in Navidrome live in their own databases, which only
fit if the files keep their old paths; plan that part before you start using the new server.

## Sync server (tympanicz-sync)

Optional server that keeps Tympanicz accounts and syncs settings, themes and trims between
your devices. You host it yourself; nothing goes to the Tympanicz project.

### Run with Docker

1. Get the code:

   ```sh
   git clone https://github.com/Evelynnsrepos/tympanicz-manager
   ```

2. Go into its folder:

   ```sh
   cd tympanicz-manager
   ```

3. Build the server's image and name it `tympanicz-sync`:

   ```sh
   docker build -t tympanicz-sync server
   ```

4. Start it:

   ```sh
   docker run -d --name tympanicz-sync -p 127.0.0.1:8787:8787 -v tympanicz-sync:/data tympanicz-sync
   ```

   - `-d` runs it in the background, and `--name` is what you call it in later commands.
   - `-p 127.0.0.1:8787:8787` makes it reachable on port 8787, only from this machine. HTTPS, below, opens it to others.
   - `-v tympanicz-sync:/data` keeps the accounts in a Docker volume, so they survive an update.

5. Make an invite code. Everyone who gets an account needs their own, so run this once per person:

   ```sh
   docker exec tympanicz-sync tympanicz-sync --create-invite
   ```

### HTTPS

The server speaks plain HTTP and should sit behind a reverse proxy with TLS. The app refuses
plain `http://` except for `localhost` and LAN addresses. Caddy example:

```
sync.example.com {
    reverse_proxy 127.0.0.1:8787
}
```

### Accounts

In the app: Settings > Your Tympanicz profile > Link to server. Enter the server address, the
invite code, a username and a password (10+ characters). The profile on that device keeps its id
and its data is uploaded. Other devices then use "Sign in to server" with the same username.

### Data and privacy

Stored in `/data/tympanicz-sync.sqlite`: username, password hash (PBKDF2-SHA256), hashed
session tokens, and the synced documents. No email, no IP addresses, no logs of requests.
Users export or delete their own account from the app. If you host for other people, you are
the controller under the GDPR: give them `PRIVACY-TEMPLATE.md` filled in.

Back up by copying the database file while the container is stopped. Deleted accounts stay in
old backups until you rotate them; say so in your notice.

### Build without Docker

Needs Qt 6.8+ with Qt HttpServer and the SQLite driver.

1. In the folder with the code, prepare the build:

   ```sh
   cmake -S server -B build-server
   ```

2. Compile it:

   ```sh
   cmake --build build-server
   ```

3. Start it. `--data` is the folder for the accounts, and `--listen 127.0.0.1` keeps it to this machine:

   ```sh
   ./build-server/tympanicz-sync --data ./sync-data --listen 127.0.0.1 --port 8787
   ```

## Music server (Navidrome + tympanicz-fetch)

Tympanicz plays music from **Navidrome** and fills it with **tympanicz-fetch**, a small
downloader service that runs yt-dlp on your server. Design notes: [docs/MUSIC_PIPELINE.md](../docs/MUSIC_PIPELINE.md).

> Downloading from YouTube breaks YouTube's Terms of Service and the songs are copyrighted.
> Keep this for your own listening on your home network; don't expose port 8765 to the internet.

### 1. Navidrome

Already running? Note the folder it reads music from (its `MusicFolder` / the `/music` volume).
Otherwise see <https://www.navidrome.org/docs/installation/>.

### 2. tympanicz-fetch

On the machine that has the music folder (needs Docker):

1. Get the code:

   ```sh
   git clone https://github.com/Evelynnsrepos/tympanicz-manager
   ```

2. Go into its server folder:

   ```sh
   cd tympanicz-manager/server
   ```

3. Make your own settings file from the example:

   ```sh
   cp .env.example .env
   ```

4. Open it and set `FETCH_TOKEN`, `MUSIC_FOLDER`, `NAVIDROME_URL`, the Navidrome login, and `PUID` and `PGID`. The file
   explains each one:

   ```sh
   nano .env
   ```

5. Build and start the downloader. `-d` runs it in the background, and `--no-deps fetch` leaves the other services out:

   ```sh
   docker compose up -d --build --no-deps fetch
   ```

6. Check that it runs. It should answer `{"ok": true}`:

   ```sh
   curl http://localhost:8765/health
   ```

Downloads land in `MUSIC_FOLDER/<Artist>/<Album or Singles>/<Title>.<ext>`, tagged and with a
square cover. When a batch finishes, the service asks Navidrome to rescan and creates or extends
playlists (YouTube playlists keep their name; lists and Spotify imports use theirs).

Without Docker: `pip install -r fetch/requirements.txt`, install ffmpeg and [Deno](https://deno.com)
(yt-dlp needs a JavaScript runtime for YouTube), then run `python -m tympanicz_fetch` inside `fetch/`
with the same variables as in `.env.example` plus `MUSIC_DIR` and `DATA_DIR`.

Audiobookshelf can show the same files too: add a music library pointing at the same folder.

### 3. In the app

Settings → Music server: Navidrome URL + login, and the fetch service URL
(`http://<server>:8765`) + `FETCH_TOKEN`. Then use **Get music**.

Music files you drop on the app's window go through the same service into the music folder. If the app says
the service is too old for that, update it: run `install.sh` again, or `docker compose up -d --build --no-deps fetch`.

### Formats

| Preset | File | Notes |
|---|---|---|
| `opus` (default) | `.opus` | Best quality per size, YouTube's native audio, no re-encode. Navidrome transcodes it for iPhones. |
| `m4a` | `.m4a` | AAC, plays everywhere without transcoding. Usually no re-encode either. |
| `mp3` | `.mp3` | 320 kbps re-encode, for old players. |

### Age-restricted videos

Export your YouTube cookies (e.g. with a "cookies.txt" browser extension) to
`server/fetch-data/cookies.txt`. Optional.

### Spotify

See [tools/spotify-export](../tools/spotify-export/README.md).

### New music every week

**The private way.** Two Navidrome plugins make mixes on your own server and send nothing out. They only know songs
you already have. Their playlists show up in the app like any other. Setup for both:
<https://www.navidrome.org/docs/usage/integration/discover-music/>

- NaviBeat Mixes makes playlists from what you play, star and rate.
- AudioMuse-AI listens to your files to find songs that sound alike. It also makes the app's autoplay and similar
  artists better.

**Songs you don't have yet.** [ListenBrainz](https://listenbrainz.org) makes a playlist of new songs for you every
Monday, and the downloader can fetch it. This is off until you turn it on, because it isn't private: ListenBrainz gets
every song you play, and your listening history and playlists are public there.

1. Make a ListenBrainz account. It doesn't need your real name.
2. In Navidrome, open your personal settings and turn on **Scrobble to ListenBrainz**. Paste the user token from your
   ListenBrainz settings.
3. In the app, open **Music**, then **Get music**, then **New music every week…**, and enter the ListenBrainz name.

The songs land in the playlist **Weekly new music**, which is replaced every week. The files stay in your music folder,
so it grows by up to a playlist a week. To stop, remove it under **Following**, and turn off the scrobbling in Navidrome.

### API (for the app or scripts)

All routes except `/health` need `Authorization: Bearer <FETCH_TOKEN>`.

| Call | Body / result |
|---|---|
| `GET /presets` | available formats |
| `POST /jobs` | `{url}` (song, playlist, channel, album) or `{query}` (a search or "Artist - Title") or `{text}` (a whole list, see below), plus optional `preset`, `playlistName`, `cutNonMusic` (SponsorBlock) → `{id}` |
| `GET /jobs`, `GET /jobs/{id}` | queue with per-song state and progress |
| `POST /jobs/{id}/cancel`, `/retry` | |
| `GET /review` | searches that weren't a confident match, with up to 5 candidates |
| `POST /items/{id}/choose` `{videoId}`, `POST /items/{id}/skip` | answer a review |
| `GET/POST /subscriptions`, `DELETE /subscriptions/{id}` | follow a playlist/channel, or `https://listenbrainz.org/user/<name>` for weekly new music: `{url, preset?, playlistName?, intervalHours?}` |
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
