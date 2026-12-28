# HTTP JSON API of the fetch service (stdlib http.server). Every route except /health needs
# "Authorization: Bearer <FETCH_TOKEN>". The Tympanicz app polls /jobs for live progress.
import hmac
import json
import logging
import re
import sqlite3
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from . import uploads
from .importers import is_url, parse_lines, parse_spotify
from .ytdlp_runner import DEFAULT_PRESET, PRESETS

log = logging.getLogger(__name__)
MAX_BODY = 32 * 1024 * 1024  # a big Spotify export is a few MB


class ApiError(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


def make_server(host, port, token, store, worker, music_dir, accounts=None):
    """accounts: (token, function) for POST /accounts, which only the sync server may call."""
    routes = []

    def route(method, pattern):
        def deco(fn):
            routes.append((method, re.compile(f"^{pattern}$"), fn))
            return fn
        return deco

    def preset_of(body):
        preset = body.get("preset") or DEFAULT_PRESET
        if preset not in PRESETS:
            raise ApiError(400, f"unknown preset {preset}")
        return preset

    @route("GET", "/presets")
    def presets(_b, _m):
        return {"default": DEFAULT_PRESET, "presets": [{"id": k, "label": v["label"]} for k, v in PRESETS.items()]}

    @route("POST", "/jobs")
    def add_job(body, _m):
        """{url | query | text, preset?, playlistName?, cutNonMusic?}"""
        playlist = (body.get("playlistName") or "").strip() or None
        if body.get("url"):
            if not is_url(body["url"]):
                raise ApiError(400, "url must start with http(s)://")
            entries, label = [{"source": body["url"], "artist": "", "title": "", "playlist": playlist}], body["url"]
        elif body.get("query"):
            entries, label = parse_lines(body["query"], playlist), body["query"]
        elif body.get("text"):
            entries, label = parse_lines(body["text"], playlist), body.get("label") or "Imported list"
        else:
            raise ApiError(400, "give url, query or text")
        if not entries:
            raise ApiError(400, "nothing to download")
        job = store.add_job(label[:200], preset_of(body), body.get("cutNonMusic"), entries)
        worker.wake.set()
        return {"id": job}

    @route("POST", "/import/spotify")
    def spotify(body, _m):
        """{export: <spotify-export JSON>, preset?}"""
        try:
            entries = parse_spotify(body.get("export"))
        except ValueError as e:
            raise ApiError(400, str(e))
        job = store.add_job("Spotify import", preset_of(body), False, entries)
        worker.wake.set()
        return {"id": job, "tracks": len(entries)}

    @route("GET", "/jobs")
    def jobs(_b, _m):
        return {"jobs": store.jobs()}

    @route("GET", r"/jobs/(\d+)")
    def job(_b, m):
        j = store.job(int(m[1]))
        if not j:
            raise ApiError(404, "no such job")
        return {**j, "items": store.items(j["id"])}

    @route("POST", r"/jobs/(\d+)/cancel")
    def cancel(_b, m):
        store.cancel_job(int(m[1]))
        return {}

    @route("POST", r"/jobs/(\d+)/retry")
    def retry(_b, m):
        store.retry_job(int(m[1]))
        worker.wake.set()
        return {}

    @route("GET", "/review")
    def review(_b, _m):
        return {"items": store.review_items()}

    @route("POST", r"/items/(\d+)/choose")
    def choose(body, m):
        vid = str(body.get("videoId") or "")
        if not re.fullmatch(r"[\w-]{6,20}", vid):
            raise ApiError(400, "bad videoId")
        worker.choose(int(m[1]), vid)
        return {}

    @route("POST", r"/items/(\d+)/skip")
    def skip(_b, m):
        store.update_item(int(m[1]), state="cancelled", candidates=None)
        worker.wake.set()
        return {}

    @route("GET", "/subscriptions")
    def subs(_b, _m):
        return {"subscriptions": store.subscriptions(), "weekly": True}  # weekly: takes ListenBrainz links

    @route("POST", "/subscriptions")
    def add_sub(body, _m):
        """{url, preset?, playlistName?, intervalHours?}"""
        if not is_url(body.get("url") or ""):
            raise ApiError(400, "url must start with http(s)://")
        hours = min(max(1.0, float(body.get("intervalHours") or 6)), 24.0 * 365)
        sid = store.add_subscription(body["url"], preset_of(body), (body.get("playlistName") or "").strip(), hours)
        worker.wake.set()
        return {"id": sid}

    @route("DELETE", r"/subscriptions/(\d+)")
    def del_sub(_b, m):
        store.delete_subscription(int(m[1]))
        return {}

    @route("GET", "/upload")
    def upload_types(_b, _m):
        return {"types": sorted(uploads.TYPES)}

    @route("POST", "/scan")
    def scan(_b, _m):
        """Navidrome looks for new songs now; it answers before it is done."""
        if worker.subsonic:
            try:
                worker.subsonic.call("startScan")
            except Exception as e:
                raise ApiError(502, f"Navidrome: {e}")
        return {}

    class Handler(BaseHTTPRequestHandler):
        server_version = "tympanicz-fetch"
        timeout = 60  # a client that stops sending must not hold a thread for ever

        def _send(self, status, payload):
            data = json.dumps(payload).encode()
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def _handle(self, method):
            path = self.path.split("?", 1)[0].rstrip("/") or "/"
            if path == "/health":
                return self._send(200, {"ok": True})
            auth = self.headers.get("Authorization", "")
            for_accounts = accounts and path == "/accounts"
            if not hmac.compare_digest(auth.encode(), f"Bearer {accounts[0] if for_accounts else token}".encode()):
                return self._send(401, {"error": "bad or missing token"})
            try:
                length = int(self.headers.get("Content-Length") or 0)
                if length < 0:
                    raise ApiError(400, "bad Content-Length")
                if method == "POST" and path == "/upload":  # the file itself, not JSON
                    query = urllib.parse.parse_qs(self.path.partition("?")[2])
                    return self._send(200, uploads.receive(self.rfile, length, query.get("name", [""])[0], music_dir))
                if length > MAX_BODY:
                    raise ApiError(413, "body too large")
                body = json.loads(self.rfile.read(length) or b"{}") if length else {}
                if not isinstance(body, dict):
                    raise ApiError(400, "body must be a JSON object")
                if for_accounts and method == "POST":
                    return self._send(200, accounts[1](str(body["username"]), str(body["password"])))
                for m_, rx, fn in routes:
                    match = rx.match(path)
                    if m_ == method and match:
                        return self._send(200, fn(body, match))
                raise ApiError(404, "not found")
            except ApiError as e:
                self._send(e.status, {"error": str(e)})
            except uploads.UploadError as e:
                self.close_connection = True  # the rest of the file may still be on its way
                self._send(e.status, {"error": str(e)})
            except json.JSONDecodeError:
                self._send(400, {"error": "invalid JSON"})
            except (AttributeError, KeyError, OverflowError, TypeError, ValueError, sqlite3.Error) as e:
                # Mostly a field of the wrong type, such as a number for a name.
                log.warning("%s %s: %r", method, path, e)
                self._send(400, {"error": "malformed request"})

        def do_GET(self):
            self._handle("GET")

        def do_POST(self):
            self._handle("POST")

        def do_DELETE(self):
            self._handle("DELETE")

        def log_message(self, *_):
            pass

    return ThreadingHTTPServer((host, port), Handler)
