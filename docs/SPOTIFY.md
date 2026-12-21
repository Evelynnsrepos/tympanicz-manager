# Spotify

Tympanicz can browse your Spotify library and remote-control Spotify playback. It only uses
Spotify's **official Web API**, the way Spotify allows for personal apps, so your account is
not put at risk. No Spotify audio passes through Tympanicz and nothing is downloaded: the music
plays in the Spotify app (phone, desktop, web player) or on any Spotify Connect speaker.

## What you need

- **Spotify Premium.** Since February 2026 Spotify only lets personal ("Development Mode") apps
  work for Premium accounts, and playback control always needed Premium.
- **Your own Spotify Client ID** (free, two minutes, once). Tympanicz has no central app or
  server (see ACCOUNTS.md), so each person registers their own. One Client ID can be shared with
  up to 5 Spotify accounts, for example a household.

## One-time setup

1. Open <https://developer.spotify.com/dashboard> and log in with your Spotify account.
2. **Create app**. Any name and description. Redirect URI: `http://127.0.0.1:8888/callback`
   (click Add). Tick **Web API**. Accept the terms and save.
3. Open the app's **Settings** and copy the **Client ID**.
4. Others sharing the Client ID: add their Spotify email under **User Management**.
5. In Tympanicz: Settings › Connections › Spotify (or Music › Spotify), paste the Client ID,
   press **Sign in with Spotify** and allow access in the browser tab.

The login is remembered (the refresh token is kept in the system keychain), so you sign in once.
The same Client ID works for `tools/spotify-export`.

## Using it

Music › Spotify shows your playlists, liked songs and a search box. Tap a song and Spotify plays
it, carrying on through the playlist. The bar at the bottom shows what Spotify is playing, on
which device, with previous / play-pause / next and a seek bar. **Play on…** lists your Spotify
devices and moves playback to the one you pick.

If nothing is playing, open Spotify on any device first: Spotify only accepts commands for a
device that is online.

## Limits (set by Spotify, not Tympanicz)

- Personal apps can only open playlists you own or collaborate on; other playlists show
  "Spotify refused this". Liked songs and search always work.
- Search returns at most 10 songs.
- Trims, the equalizer, the audio cleanup and the mixer don't apply, because the sound comes out
  of Spotify, not Tympanicz.
- On iPhone and iPad, iOS may pause Tympanicz while the login runs in the browser, so the login
  can fail to come back; if so, try again and return to Tympanicz quickly after allowing access.

## How it works (for developers)

`src/sources/SpotifyAuth` does the PKCE login with a one-shot listener on 127.0.0.1:8888 and
refreshes tokens. `src/sources/SpotifySource` calls the Web API: `/me/playlists`,
`/playlists/{id}/items`, `/me/tracks`, `/search`, and the `/me/player` endpoints. The playback
state is polled every 3 seconds, only while the Spotify tab is on screen.

Never add librespot, spotifyd-in-app, stream capture or downloading of Spotify audio: those
break Spotify's terms and can get the user's account banned.
