# tympanicz-sync

Optional server that keeps Tympanicz accounts and syncs settings, themes and trims between
your devices. You host it yourself; nothing goes to the Tympanicz project.

## Run with Docker

```sh
docker build -t tympanicz-sync server          # from the repo root
docker run -d --name tympanicz-sync -p 127.0.0.1:8787:8787 -v tympanicz-sync:/data tympanicz-sync
docker exec tympanicz-sync tympanicz-sync --create-invite   # one code per person
```

## HTTPS

The server speaks plain HTTP and should sit behind a reverse proxy with TLS. The app refuses
plain `http://` except for `localhost` and LAN addresses. Caddy example:

```
sync.example.com {
    reverse_proxy 127.0.0.1:8787
}
```

## Accounts

In the app: Settings > Your Tympanicz profile > Link to server. Enter the server address, the
invite code, a username and a password (10+ characters). The profile on that device keeps its id
and its data is uploaded. Other devices then use "Sign in to server" with the same username.

## Data and privacy

Stored in `/data/tympanicz-sync.sqlite`: username, password hash (PBKDF2-SHA256), hashed
session tokens, and the synced documents. No email, no IP addresses, no logs of requests.
Users export or delete their own account from the app. If you host for other people, you are
the controller under the GDPR: give them `PRIVACY-TEMPLATE.md` filled in.

Back up by copying the database file while the container is stopped. Deleted accounts stay in
old backups until you rotate them; say so in your notice.

## Build without Docker

Needs Qt 6.8+ with Qt HttpServer and the SQLite driver.

```sh
cmake -S server -B build-server && cmake --build build-server
./build-server/tympanicz-sync --data ./sync-data --listen 127.0.0.1 --port 8787
```
