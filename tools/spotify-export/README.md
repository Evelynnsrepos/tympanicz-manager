# Spotify export

`spotify_export.py` saves your Spotify playlists and liked songs (names only, no audio) to
`spotify-export.json`, and can hand that straight to tympanicz-fetch, which finds each song on
YouTube and builds the same playlists in Navidrome. Python 3.9+, no packages needed.

To play the playlists without downloading anything, you don't need this script: Music › Mixes ›
Import from Spotify reads the "Download your data" zip itself.

## Option A: Spotify Web API (has song lengths, best matching)

1. Go to <https://developer.spotify.com/dashboard>, create an app (any name), choose "Web API",
   and add the redirect URI `http://127.0.0.1:8888/callback`. Copy its **Client ID**.
2. Paste this into a terminal in this folder, and put your own values in place of the words in capitals before you
   press Enter:

   ```sh
   python3 spotify_export.py --client-id CLIENT_ID --upload http://SERVER:8765 --token FETCH_TOKEN --preset opus
   ```

   - `CLIENT_ID` is what you copied in step 1.
   - `SERVER` is the address of the machine that runs tympanicz-fetch, and `FETCH_TOKEN` is the token from its settings.
   - `--preset opus` is the file format; `m4a` and `mp3` work too.

A browser tab asks you to allow read access. Spotify only lets small personal apps read some
playlists (mainly ones you own); skipped ones are listed, and option B includes them.

## Option B: "Download your data" (no developer account)

1. Spotify → Account → Privacy settings → Download your data → **Account data**. The email
   with `my_spotify_data.zip` takes a few days.
2. Put the zip in this folder, paste this into a terminal there, and put your own values in place of `SERVER` and
   `FETCH_TOKEN` (explained in option A) before you press Enter:

   ```sh
   python3 spotify_export.py --from-zip my_spotify_data.zip --upload http://SERVER:8765 --token FETCH_TOKEN
   ```

This has no song lengths, so a few more songs may land in the review list.

## Options

- `--only "Name"` (repeatable): export just those playlists.
- Leave out `--upload` to only write the JSON; upload it later in the app (Get music → Spotify import).

Reading your own data for personal use is fine, but Spotify's developer terms restrict moving their
data into other services, which is why this is a separate script and not part of the app.
