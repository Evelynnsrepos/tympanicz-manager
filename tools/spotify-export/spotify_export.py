#!/usr/bin/env python3
# Exports your Spotify playlists and liked songs to a tympanicz-import/1 JSON file (no audio),
# from the Spotify Web API or from Spotify's "Download your data" zip, and can send it to tympanicz-fetch.
import argparse
import base64
import hashlib
import http.server
import json
import secrets
import sys
import urllib.error
import urllib.parse
import urllib.request
import webbrowser
import zipfile

FORMAT = "tympanicz-import/1"
REDIRECT = "http://127.0.0.1:8888/callback"
SCOPES = "playlist-read-private playlist-read-collaborative user-library-read"
API = "https://api.spotify.com/v1"


# ---------- Web API ----------
def login(client_id):
    """Browser login with PKCE (no client secret). Returns an access token."""
    verifier = secrets.token_urlsafe(64)
    challenge = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).rstrip(b"=").decode()
    state = secrets.token_urlsafe(16)
    url = "https://accounts.spotify.com/authorize?" + urllib.parse.urlencode({
        "client_id": client_id, "response_type": "code", "redirect_uri": REDIRECT, "scope": SCOPES,
        "code_challenge_method": "S256", "code_challenge": challenge, "state": state})
    got = {}

    class Callback(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            q = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
            if q.get("state", [""])[0] == state:
                got.update({k: v[0] for k, v in q.items()})
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"Done, you can close this tab and go back to the terminal.")

        def log_message(self, *_):
            pass

    print("Opening the Spotify login in your browser. If it doesn't open, visit:\n" + url)
    webbrowser.open(url)
    server = http.server.HTTPServer(("127.0.0.1", 8888), Callback)
    while "code" not in got and "error" not in got:
        server.handle_request()
    if "error" in got:
        sys.exit(f"Spotify login failed: {got['error']}")
    body = urllib.parse.urlencode({"grant_type": "authorization_code", "code": got["code"], "redirect_uri": REDIRECT,
                                   "client_id": client_id, "code_verifier": verifier}).encode()
    with urllib.request.urlopen("https://accounts.spotify.com/api/token", data=body, timeout=30) as r:
        return json.load(r)["access_token"]


def _get(token, url):
    req = urllib.request.Request(url if url.startswith("http") else API + url,
                                 headers={"Authorization": f"Bearer {token}"})
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r)


def _pages(token, url):
    while url:
        page = _get(token, url)
        yield from page.get("items") or []
        url = page.get("next")


def track_from_api(t):
    """Spotify track object -> export track, or None for podcasts/local files without a title."""
    if not t or t.get("type", "track") != "track" or not t.get("name"):
        return None
    return {"title": t["name"], "artists": [a.get("name", "") for a in t.get("artists") or []],
            "album": (t.get("album") or {}).get("name", ""), "durationMs": t.get("duration_ms"),
            "isrc": (t.get("external_ids") or {}).get("isrc")}


def export_api(token):
    out = []
    liked = [track_from_api(it.get("track")) for it in _pages(token, "/me/tracks?limit=50")]
    out.append({"name": "Liked Songs", "tracks": [t for t in liked if t]})
    print(f"Liked Songs: {len(out[0]['tracks'])} tracks")
    for pl in _pages(token, "/me/playlists?limit=50"):
        try:
            try:
                items = list(_pages(token, f"/playlists/{pl['id']}/items?limit=50"))
            except urllib.error.HTTPError as e:
                if e.code != 404:
                    raise
                items = list(_pages(token, f"/playlists/{pl['id']}/tracks?limit=50"))  # older API name
        except urllib.error.HTTPError as e:
            # Spotify only lets developer-mode apps read some playlists (e.g. ones you don't own).
            print(f"  skipped '{pl.get('name')}' (Spotify said {e.code}); the data-download zip includes it")
            continue
        tracks = [track_from_api(it.get("item") or it.get("track")) for it in items]
        out.append({"name": pl.get("name") or "Spotify playlist", "tracks": [t for t in tracks if t]})
        print(f"{out[-1]['name']}: {len(out[-1]['tracks'])} tracks")
    return out


# ---------- "Download your data" zip ----------
def export_zip(path):
    """Reads Playlist*.json and YourLibrary.json from Spotify's account data zip."""
    out = []
    with zipfile.ZipFile(path) as z:
        for name in sorted(z.namelist()):
            base = name.rsplit("/", 1)[-1]
            if base.startswith("Playlist") and base.endswith(".json"):
                for pl in json.loads(z.read(name)).get("playlists") or []:
                    tracks = []
                    for it in pl.get("items") or []:
                        t = it.get("track") or {}
                        if t.get("trackName"):
                            tracks.append({"title": t["trackName"], "artists": [t.get("artistName", "")],
                                           "album": t.get("albumName", ""), "durationMs": None, "isrc": None})
                    out.append({"name": pl.get("name") or "Spotify playlist", "tracks": tracks})
            elif base == "YourLibrary.json":
                lib = json.loads(z.read(name)).get("tracks") or []
                out.insert(0, {"name": "Liked Songs", "tracks": [
                    {"title": t["track"], "artists": [t.get("artist", "")], "album": t.get("album", ""),
                     "durationMs": None, "isrc": None} for t in lib if t.get("track")]})
    if not out:
        sys.exit("No Playlist*.json or YourLibrary.json found in that zip")
    return out


def upload(doc, url, token, preset):
    req = urllib.request.Request(url.rstrip("/") + "/import/spotify", method="POST",
                                 data=json.dumps({"export": doc, "preset": preset}).encode(),
                                 headers={"Authorization": f"Bearer {token}", "Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=60) as r:
        res = json.load(r)
    print(f"Sent to tympanicz-fetch: job {res['id']}, {res['tracks']} tracks queued")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__ or "Export Spotify playlists for Tympanicz")
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--client-id", help="Client ID of your app at developer.spotify.com")
    src.add_argument("--from-zip", help="Path to the my_spotify_data.zip from Spotify's privacy page")
    ap.add_argument("--out", default="spotify-export.json", help="Where to write the export")
    ap.add_argument("--only", action="append", help="Only export playlists with this name (repeatable)")
    ap.add_argument("--upload", help="tympanicz-fetch URL, e.g. http://192.168.178.60:8765")
    ap.add_argument("--token", help="FETCH_TOKEN of the fetch service (needed with --upload)")
    ap.add_argument("--preset", default="opus", choices=["opus", "m4a", "mp3"])
    a = ap.parse_args(argv)
    playlists = export_zip(a.from_zip) if a.from_zip else export_api(login(a.client_id))
    if a.only:
        playlists = [p for p in playlists if p["name"] in a.only]
    doc = {"format": FORMAT, "source": "spotify", "playlists": playlists}
    with open(a.out, "w", encoding="utf-8") as f:
        json.dump(doc, f, ensure_ascii=False, indent=1)
    print(f"Wrote {a.out}: {len(playlists)} playlists, {sum(len(p['tracks']) for p in playlists)} tracks")
    if a.upload:
        if not a.token:
            sys.exit("--upload needs --token")
        upload(doc, a.upload, a.token, a.preset)


if __name__ == "__main__":
    main()
