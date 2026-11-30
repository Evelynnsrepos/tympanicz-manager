# Promo demo server: a tiny fake Audiobookshelf API (stdlib only, plus covers.py for artwork)
# serving a made-up library of books, albums and podcasts, so the app can be filmed with full shelves.
# Usage: python3 mock_abs.py [port]   (any username/password logs in; token is "demo")
import hashlib
import io
import json
import subprocess
import sys
import tempfile
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from covers import cover

BOOKS = [  # title, author, narrator, series, genre, hours
    ("The Quiet Orbit", "Mara Velde", "Ines Hart", "Lantern Cycle #1", "Science Fiction", 11.2),
    ("Salt and Starlight", "Mara Velde", "Ines Hart", "Lantern Cycle #2", "Science Fiction", 12.8),
    ("Harbor of Glass", "Mara Velde", "Ines Hart", "Lantern Cycle #3", "Science Fiction", 14.1),
    ("A Field Guide to Fog", "Tobin Rask", "Lee Amari", "", "Nature", 6.5),
    ("The Clockmaker's Daughter Sleeps", "Odile Brenner", "Sam Quill", "", "Mystery", 9.3),
    ("Neon Monastery", "Kei Arada", "Rhea Tull", "Neon #1", "Cyberpunk", 10.4),
    ("Ghosts of the Copper Coast", "Kei Arada", "Rhea Tull", "Neon #2", "Cyberpunk", 11.9),
    ("Small Gods of the Kitchen", "Pia Lund", "Ola Brook", "", "Fantasy", 8.1),
    ("The Long Way Down River", "Jonah Ferris", "Ines Hart", "", "Adventure", 13.6),
    ("Wild Arithmetic", "Dr. Nell Opie", "Nell Opie", "", "Science", 7.2),
    ("Paper Lanterns", "Yuki Sato-Brandt", "Mina Cole", "", "Literary", 9.9),
    ("The Hollow Crown of Ash", "Ren Calloway", "Sam Quill", "Ashen #1", "Fantasy", 18.4),
    ("Embers Remember", "Ren Calloway", "Sam Quill", "Ashen #2", "Fantasy", 19.7),
    ("Deep Work for Dreamers", "Avery Kline", "Avery Kline", "", "Self-Help", 5.4),
    ("Midnight at the Observatory", "Odile Brenner", "Lee Amari", "", "Mystery", 8.8),
    ("Tides of Velvet", "Lia Moreau", "Mina Cole", "", "Romance", 10.1),
    ("The Cartographer's Last Map", "Jonah Ferris", "Rhea Tull", "", "Adventure", 12.0),
    ("Signal in the Static", "Kei Arada", "Ola Brook", "", "Thriller", 9.6),
]
ALBUMS = [  # album, artist, genre
    ("Velvet Hours", "Nova Lake", "Synthwave"), ("Paper Moons", "The Hollow Pines", "Indie"),
    ("Low Tide Radio", "Coral Static", "Lo-fi"), ("Glass Garden", "Iris Vale", "Dream Pop"),
    ("Midnight Arcade", "Pixel Saints", "Electronic"), ("Golden Hour Club", "Sunny Dae", "Funk"),
    ("Northern Static", "Aurora Unit", "Ambient"), ("Heartbeat Hotel", "Nova Lake", "Synthwave"),
    ("Slow Bloom", "Iris Vale", "Dream Pop"), ("Concrete Jungle Lullabies", "Coral Static", "Lo-fi"),
]
PODCASTS = [("Late Night Linux-ish", "Two Penguins"), ("The Slow Science Hour", "Dr. Nell Opie"),
            ("Kitchen Table Mysteries", "Odile & Friends"), ("Pixels & Pints", "Pixel Saints"),
            ("Small Talk, Big Ideas", "Avery Kline"), ("Under the Floorboards", "Ren Calloway")]

NOW = int(time.time() * 1000)
ITEMS, LIBS = {}, [{"id": "lib-books", "name": "Audiobooks", "mediaType": "book"},
                   {"id": "lib-music", "name": "Music", "mediaType": "book"},
                   {"id": "lib-pods", "name": "Podcasts", "mediaType": "podcast"}]


def add(lib, idx, title, author, dur, **meta):
    iid = f"{lib[4:]}-{idx}"
    ITEMS[iid] = {"id": iid, "libraryId": lib, "mediaType": "podcast" if lib == "lib-pods" else "book",
                  "addedAt": NOW - idx * 86400000 * 3, "updatedAt": NOW,
                  "media": {"metadata": {"title": title, "authorName": author, "author": author, **meta},
                            "duration": dur, "numTracks": 1, "coverPath": "/c.png"},
                  "_cover": (title, author)}


for i, (t, a, n, s, g, h) in enumerate(BOOKS):
    add("lib-books", i, t, a, h * 3600, narratorName=n, seriesName=s, genres=[g])
for i, (al, ar, g) in enumerate(ALBUMS):
    add("lib-music", i, al, ar, 2400, album=al, artists=[ar], albumArtist=ar, genres=[g])
for i, (t, a) in enumerate(PODCASTS):
    add("lib-pods", i, t, a, 3600, genres=["Podcast"])

PROGRESS = {"books-0": 0.62, "books-5": 0.18, "books-11": 0.41, "books-3": 0.9, "music-2": 0.3, "pods-1": 0.5}


def public(it):
    out = {k: v for k, v in it.items() if not k.startswith("_")}
    if it["id"] in PROGRESS:
        out["userMediaProgress"] = {"progress": PROGRESS[it["id"]], "currentTime": PROGRESS[it["id"]] * 3000}
    return out


def user():
    prog = [{"id": f"p-{k}", "libraryItemId": k, "episodeId": "", "progress": v, "isFinished": False,
             "currentTime": v * 3000, "duration": ITEMS[k]["media"]["duration"],
             "lastUpdate": NOW} for k, v in PROGRESS.items()]
    return {"id": "u1", "username": "evelynn", "type": "admin", "token": "demo", "accessToken": "demo",
            "mediaProgress": prog, "bookmarks": []}


def chapters(dur, n=12):
    return [{"id": i, "start": dur / n * i, "end": dur / n * (i + 1), "title": f"Chapter {i + 1}"} for i in range(n)]


def shelves(lib):
    items = [public(i) for i in ITEMS.values() if i["libraryId"] == lib]
    started = [i for i in items if "userMediaProgress" in i]
    return [{"id": "continue-listening", "label": "Continue Listening", "type": "book", "entities": started},
            {"id": "recently-added", "label": "Recently Added", "type": "book", "entities": items[:10]},
            {"id": "discover", "label": "Discover", "type": "book", "entities": items[::-1][:10]}]


def stats():
    day = 86400
    days = {time.strftime("%Y-%m-%d", time.localtime(time.time() - d * day)): (d * 977 % 5400) + 1200 for d in range(30)}
    top = {k: {"mediaMetadata": ITEMS[k]["media"]["metadata"], "timeListening": 3600 * (9 - n)}
           for n, k in enumerate(["books-0", "books-11", "music-2", "books-5", "pods-1"])}
    return {"totalTime": sum(days.values()) + 400000, "today": days[time.strftime("%Y-%m-%d")], "days": days, "items": top}


AUDIO = Path(tempfile.gettempdir()) / "tympanicz-demo.mp3"
COVERS = {}


def cover_png(iid):
    if iid not in COVERS:
        buf = io.BytesIO()
        title, author = ITEMS[iid]["_cover"]
        cover(title, author, int(hashlib.md5(iid.encode()).hexdigest()[:8], 16), 400).save(buf, "PNG")
        COVERS[iid] = buf.getvalue()
    return COVERS[iid]


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, body, ctype="application/json", code=200):
        data = body if isinstance(body, bytes) else json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def send_audio(self):   # with Range support so the player can seek
        data = AUDIO.read_bytes()
        rng = self.headers.get("Range", "")
        if not rng.startswith("bytes="):
            return self.send(data, "audio/mpeg")
        a, _, b = rng[6:].partition("-")
        start, end = int(a or 0), min(int(b) if b else len(data) - 1, len(data) - 1)
        self.send_response(206)
        self.send_header("Content-Type", "audio/mpeg")
        self.send_header("Accept-Ranges", "bytes")
        self.send_header("Content-Range", f"bytes {start}-{end}/{len(data)}")
        self.send_header("Content-Length", str(end - start + 1))
        self.end_headers()
        self.wfile.write(data[start:end + 1])

    def route(self, method):
        path = self.path.split("?")[0].rstrip("/")
        parts = path.split("/")[1:]
        if path in ("/login", "/api/authorize"):
            return self.send({"user": user()})
        if path == "/api/libraries":
            return self.send({"libraries": LIBS})
        if len(parts) == 4 and parts[:2] == ["api", "libraries"]:
            lib, what = parts[2], parts[3]
            if what == "items":
                return self.send({"results": [public(i) for i in ITEMS.values() if i["libraryId"] == lib]})
            if what == "personalized":
                return self.send(shelves(lib))
            return self.send({"results": []})
        if len(parts) >= 3 and parts[:2] == ["api", "items"] and parts[2] in ITEMS:
            it = ITEMS[parts[2]]
            if len(parts) == 4 and parts[3] == "cover":
                return self.send(cover_png(it["id"]), "image/png")
            dur = it["media"]["duration"]
            track = {"index": 1, "startOffset": 0, "duration": dur, "contentUrl": "/demo-audio/a.mp3",
                     "mimeType": "audio/mpeg", "title": it["media"]["metadata"]["title"]}
            if len(parts) >= 4 and parts[3] == "play":
                return self.send({"id": "sess-" + it["id"], "libraryItemId": it["id"], "episodeId": "",
                                  "displayTitle": it["media"]["metadata"]["title"],
                                  "displayAuthor": it["media"]["metadata"]["authorName"], "duration": dur,
                                  "currentTime": PROGRESS.get(it["id"], 0) * 3000, "chapters": chapters(dur),
                                  "audioTracks": [track]})
            full = public(it)
            full["media"] = {**full["media"], "chapters": chapters(dur), "tracks": [track], "audioFiles": [track],
                             "episodes": [{"id": f"ep{n}", "title": f"Episode {40 - n}", "duration": 2700,
                                           "publishedAt": NOW - n * 6 * 86400000} for n in range(8)]
                             if it["mediaType"] == "podcast" else []}
            if "description" not in full["media"]["metadata"]:
                full["media"]["metadata"]["description"] = "A made-up title from the Tympanicz demo library."
            return self.send(full)
        if path.startswith("/demo-audio/") and AUDIO.exists():
            return self.send_audio()
        if path == "/api/playlists":
            pl = [{"id": "pl1", "name": "Road Trip", "items": [{"libraryItemId": k, "libraryItem": public(ITEMS[k])}
                                                                for k in ["music-0", "music-4", "music-7", "music-5"]]},
                  {"id": "pl2", "name": "Bedtime Stories", "items": [{"libraryItemId": k, "libraryItem": public(ITEMS[k])}
                                                                      for k in ["books-7", "books-3", "books-10"]]}]
            return self.send({"playlists": pl})
        if path == "/api/me/listening-stats":
            return self.send(stats())
        return self.send({})

    def do_GET(self):
        self.route("GET")

    def do_POST(self):
        self.rfile.read(int(self.headers.get("Content-Length") or 0))
        self.route("POST")

    do_PATCH = do_DELETE = do_POST


def make_audio():
    if not AUDIO.exists():   # a quiet one-hour tone is enough for the player to tick along
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i", "sine=f=220:d=3600",
                        "-af", "volume=0.05", "-ac", "1", "-ar", "8000", "-b:a", "8k", str(AUDIO)], check=False)


if __name__ == "__main__":
    make_audio()
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 13378
    print(f"demo server on http://127.0.0.1:{port}", flush=True)
    ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
