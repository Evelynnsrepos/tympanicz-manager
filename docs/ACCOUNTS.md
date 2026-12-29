# Accounts and sync plan

Status: built (app side in `src/account/`, server in `server/`). Decided 2026-11-30: no central server. An account lives on the
device, or on a sync server the user hosts. A local account can be linked to a server later and
keeps its id and data.

## Pieces

| Piece | Where | Job |
|---|---|---|
| `account` module | `src/account/` | Local profiles: create, switch, export, delete. Talks to the sync server. |
| `SecretStore` | `src/core/` | Keychain for server tokens and the sync token (done). |
| `tympanicz-sync` | `server/` (own CMake target, Docker image) | Self-hosted server: accounts, sync, export, deletion. Qt 6 `QHttpServer` + SQLite, so the project stays one language. |

## Local profile

- `profileId` is a random UUID made on first start. It never changes, also not when linked.
- Stored in QSettings under `profile/` (id, name, created). The profile's data is the app's
  settings, themes, trims and server list (addresses and usernames only; tokens stay in the keychain).
- One profile per device for now. No email, no real name needed.
- First run (`qml/pages/SetupPage.qml`): create the account (a name, optionally link to your own sync
  server), then sign in to Audiobookshelf, then the music server (Navidrome + Get music). Server steps
  can be skipped; `app/setupDone` in QSettings marks it finished.
- Settings page: "Export my data" (one JSON file: settings + the app's JSON data files, no secrets,
  no media) and "Delete all my data" (keychain entries, settings, app data and cache folders, then quit).

## Sync server API (v1, JSON over HTTPS)

| Call | Does |
|---|---|
| `POST /api/v1/link` `{profileId, username, password, profile}` | Creates the account with the device's `profileId` and uploads the profile. Needs an invite code from the admin, so strangers can't sign up. May answer with `logins` too, see "Logins on the sync server". |
| `POST /api/v1/login` | Username + password -> session token (kept in the keychain; the server stores only its SHA-256). |
| `POST /api/v1/session` | With a valid token: a session of its own for another device of the account (setting it up with a QR code). |
| `POST /api/v1/logout` | Ends this device's session. |
| `GET /api/v1/sync?since=<t>` / `PUT /api/v1/sync` | Per-key documents with `updatedAt` (client clock, decides conflicts) and `changed` (server clock, drives `since`). Last write wins. |
| `POST /api/v1/devices/wait`, `PUT /api/v1/devices/state`, `POST /api/v1/devices/command` | The account's devices show each other what plays and control each other. In memory only. See "Controlling another device" in ARCHITECTURE.md. |
| `GET /api/v1/export` | Everything stored for the account as one JSON file (Art. 15/20). |
| `DELETE /api/v1/account` | Deletes the account and all its rows at once (Art. 17). |

Passwords hashed with PBKDF2-SHA256, 600k iterations (QtNetwork's `QPasswordDigestor`, no extra dependency). 5 wrong passwords lock that username for 1 minute, doubling up to 1 hour. HTTPS required except for `localhost` and LAN addresses.

## GDPR (DSGVO) design rules

- **Minimisation:** username and password only. No email, no IP logging by default, no analytics.
- **Consent:** before linking, the app lists exactly what will be uploaded; nothing syncs before the user confirms.
- **Export and deletion:** built into both the app and the server, one tap each, no admin needed.
- **Retention:** deleted data is removed immediately; server backups are the admin's job (documented).
- **Controller:** whoever runs the server. `server/PRIVACY-TEMPLATE.md` gives admins who host for
  family or friends a ready notice to hand out.
- App-side privacy policy: `docs/PRIVACY.md`.

## What syncs

`LocalDocs` allow-list: trims, per-item speeds, ebook positions, audio cleanup choices, skip and
crossfade lengths, gapless and even loudness, read-aloud speed, Invidious address, profile name, selected theme and user
theme files, mixed playlists, what each channel plays with its place and queue, volumes (can be turned
off per device), channel mode and ducking, and requests for
audiobooks between your devices, with the titles of the books they make and of the files in your book folder (`maker`, `job`, `jobstate`,
`makerpreset`, `madebook`, `bookfolder`, `bookwish`, see [REMOTE-MAKING.md](REMOTE-MAKING.md)). Logins only encrypted (`login`, see below). Never: downloads, tray, file paths. Some synced settings take
effect after a restart; themes apply at once.

Sync round (every minute, a few seconds after a pause or a new song, and on "Sync now"): pull docs since the last stamp, apply those newer
than what this device last synced unless it was edited here too (local edit wins), then push local
edits. First sign-in on a new device: server data wins, local-only items are uploaded.

## Logins on the sync server

So that a new device only signs in to the sync server (`LoginVault`, `Logins` in QML, `src/transfer/`).

- **Documents** `login/abs.json`, `login/music.json`, `login/fetch.json`, one login each: the one last signed in to by hand. They sync
  like any other document; the server and older apps see only `{box}`.
- **Encryption:** the key is PBKDF2-SHA256 (600k rounds) of the sync password with the account id, made on the device and kept in its keychain.
  Each box has a random nonce and is bound to its service. The server does see the password at sign-in, so this protects a stolen
  database or backup, not against an administrator who changes the server. A device linked earlier asks for the password once
  (`SyncClient::openVault`); the QR setup hands the key over.
- **Audiobookshelf** needs a session per device, so its password is kept and every device signs in by itself. For a login from
  before this, an administrator's app makes one API key called "Tympanicz: all my devices" instead.
- **Taking them:** after each sync round, for services this device isn't signed in to, unless the user signed out here
  (`logins/signedOut`). Each login is tried once per start, so a changed password isn't sent every minute.
- **Addresses:** a login next to the sync server moves along with the address this device uses for it (home network, Tailscale).
- **Accounts for new people:** `/link` asks tympanicz-fetch (`POST /accounts`, own token `ACCOUNTS_TOKEN`), which has the administrator login, to
  make a normal user on Audiobookshelf and Navidrome with the same name and password. The sync server itself has no
  administrator login and can't reach the two. A name that exists is only used if the password fits. The answer goes into the
  reply of `/link` as `logins` and `taken`, and is stored nowhere. Off without `ACCOUNTS_TOKEN`.

## Build order (done)

1. `account` module: local profiles, export, delete-all (client only).
2. `tympanicz-sync` server MVP with Docker image: link, login, sync, export, delete.
3. App: "Link to server" flow, background sync, sign in on a second device.
4. Admin docs and privacy template.
