# End-to-end test of the API + worker with a fake yt-dlp runner and fake Navidrome (no network, no downloads).
import io
import json
import os
import socket
import sqlite3
import tempfile
import threading
import time
import unittest
import urllib.parse
import urllib.request
import wave

from mutagen.wave import WAVE
from mutagen.id3 import TALB, TPE1

from tympanicz_fetch import weekly
from tympanicz_fetch.api import make_server
from tympanicz_fetch.store import Store
from tympanicz_fetch.worker import Worker

TOKEN = "t" * 20


class FakeRunner:
    def expand(self, url):
        if "list=" not in url:
            return None
        return "My YT list", [{"url": f"https://www.youtube.com/watch?v=vid{i}", "id": f"vid{i}", "title": f"S{i}"}
                              for i in range(3)]

    def search(self, query):
        if "nonsense" in query:
            return [{"url": "https://www.youtube.com/watch?v=zzz", "id": "zzz", "title": "Cooking", "channel": "Chef",
                     "duration": 900}]
        return [{"url": "https://www.youtube.com/watch?v=mus1", "id": "mus1", "title": "Uprising",
                 "channel": "Muse - Topic", "duration": 305}]

    def probe(self, url):
        vid = url.rsplit("=", 1)[-1]
        return {"id": vid, "title": f"Artist - Song {vid}"}

    def download(self, info, preset, cut, on_progress=None, is_cancelled=None, tags=None):
        on_progress(0.5)
        return tags, f"/music/{info['id']}.opus"


class FakeSubsonic:
    def __init__(self):
        self.playlists = {}
        self.calls = []

    def call(self, method):
        self.calls.append(method)

    def scan_and_wait(self):
        pass

    def find_song(self, artist, title):
        return f"nd-{title}"

    def replace_playlist(self, name, ids):
        self.playlists[name] = list(ids)
        return len(ids)

    def sync_playlist(self, name, ids):
        self.playlists.setdefault(name, []).extend(ids)
        return len(ids)


class Service(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        os.mkdir(f"{self.tmp.name}/music")
        self.store = Store(f"{self.tmp.name}/db.sqlite")
        self.nd = FakeSubsonic()
        self.week = None  # what ListenBrainz has
        self.worker = Worker(self.store, FakeRunner(), self.nd, lambda user: self.week)
        self.worker.start()
        self.srv = make_server("127.0.0.1", 0, TOKEN, self.store, self.worker, f"{self.tmp.name}/music")
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()
        self.base = f"http://127.0.0.1:{self.srv.server_address[1]}"

    def tearDown(self):
        self.srv.shutdown()
        self.srv.server_close()
        self.tmp.cleanup()

    def call(self, method, path, body=None, token=TOKEN):
        req = urllib.request.Request(self.base + path, method=method,
                                     data=json.dumps(body).encode() if body is not None else None,
                                     headers={"Authorization": f"Bearer {token}"})
        try:
            with urllib.request.urlopen(req) as r:
                return r.status, json.load(r)
        except urllib.error.HTTPError as e:
            return e.code, json.load(e)

    def wait_finished(self, job_id):
        for _ in range(100):
            job = self.call("GET", f"/jobs/{job_id}")[1]
            if job["finished"]:
                return job
            self.worker.wake.set()
            time.sleep(0.05)
        self.fail(f"job not finished: {job}")

    def test_auth(self):
        self.assertEqual(self.call("GET", "/jobs", token="wrong")[0], 401)

    def test_playlist_link_expands_and_syncs(self):
        _, r = self.call("POST", "/jobs", {"url": "https://www.youtube.com/playlist?list=PL1", "preset": "m4a"})
        job = self.wait_finished(r["id"])
        self.assertEqual([i["state"] for i in job["items"]], ["done"] * 3)
        self.assertEqual(len(self.nd.playlists["My YT list"]), 3)
        # Same playlist again: everything is skipped, nothing downloaded twice.
        _, r = self.call("POST", "/jobs", {"url": "https://www.youtube.com/playlist?list=PL1"})
        self.assertEqual({i["state"] for i in self.wait_finished(r["id"])["items"]}, {"skipped"})

    def test_search_and_review(self):
        _, r = self.call("POST", "/jobs", {"text": "#playlist: Mix\nMuse - Uprising\nnonsense - nothing"})
        for _ in range(100):
            review = self.call("GET", "/review")[1]["items"]
            if review:
                break
            time.sleep(0.05)
        self.assertEqual(review[0]["title"], "nothing")
        self.call("POST", f"/items/{review[0]['id']}/choose", {"videoId": "zzzzzz"})
        job = self.wait_finished(r["id"])
        self.assertEqual([i["state"] for i in job["items"]], ["done", "done"])
        self.assertEqual(job["items"][0]["title"], "Uprising")  # list tags win over YouTube's
        self.assertEqual((job["items"][1]["artist"], job["items"][1]["title"]), ("nonsense", "nothing"))  # picked ones too
        self.assertEqual(len(self.nd.playlists["Mix"]), 2)

    def test_bad_input(self):
        self.assertEqual(self.call("POST", "/jobs", {"url": "file:///etc/passwd"})[0], 400)
        self.assertEqual(self.call("POST", "/jobs", {"url": "https://x.y", "preset": "flac"})[0], 400)
        self.assertEqual(self.call("POST", "/import/spotify", {"export": {}})[0], 400)

    def test_wrong_types_get_an_answer(self):
        yt = "https://www.youtube.com/watch?v=abc"
        for path, body in [("/jobs", {"url": yt, "playlistName": 5}), ("/jobs", {"url": [yt]}), ("/jobs", {"text": 7}),
                           ("/jobs", {"text": "a - b", "label": 7}), ("/jobs", {"url": yt, "preset": ["m4a"]}),
                           ("/subscriptions", {"url": yt, "intervalHours": "soon"}), ("/subscriptions", {"url": 3}),
                           ("/import/spotify", {"export": {"format": "tympanicz-import/1", "playlists": [3]}}),
                           ("/jobs/99999999999999999999999/cancel", {})]:
            self.assertEqual(self.call("POST", path, body)[0], 400, (path, body))
        self.assertEqual(self.call("GET", "/jobs")[1]["jobs"], [])
        with socket.create_connection(self.srv.server_address, timeout=5) as s:
            s.sendall(f"POST /jobs HTTP/1.1\r\nAuthorization: Bearer {TOKEN}\r\nContent-Length: -1\r\n\r\n".encode())
            self.assertIn(b" 400 ", s.recv(100))
        self.call("POST", "/subscriptions", {"url": yt, "intervalHours": float("nan")})
        self.assertEqual(self.call("GET", "/subscriptions")[1]["subscriptions"][0]["interval_hours"], 1.0)

    def upload(self, name, data):
        req = urllib.request.Request(f"{self.base}/upload?name={urllib.parse.quote(name)}", method="POST", data=data,
                                     headers={"Authorization": f"Bearer {TOKEN}"})
        try:
            with urllib.request.urlopen(req) as r:
                return r.status, json.load(r)
        except urllib.error.HTTPError as e:
            return e.code, json.load(e)

    def song(self, artist=None, album=None, seconds=1):
        out = io.BytesIO()
        with wave.open(out, "wb") as w:
            w.setnchannels(1), w.setsampwidth(2), w.setframerate(8000), w.writeframes(b"\0\0" * 8000 * seconds)
        if artist:
            tags = WAVE(io.BytesIO(out.getvalue()))
            tags.add_tags()
            tags.tags.add(TPE1(encoding=3, text=[artist]))
            tags.tags.add(TALB(encoding=3, text=[album]))
            out.seek(0)
            tags.save(out)
        return out.getvalue()

    def files(self):
        root = f"{self.tmp.name}/music"
        return sorted(os.path.relpath(os.path.join(d, f), root) for d, _, fs in os.walk(root) for f in fs)

    def test_upload_goes_to_artist_and_album(self):
        self.assertIn("flac", self.call("GET", "/upload")[1]["types"])
        song = self.song("Björk", "Homo/../genic")
        self.assertEqual(self.upload("01 Hunter.wav", song), (200, {"path": "Björk/Homo .. genic/01 Hunter.wav", "existing": False}))
        self.assertTrue(self.upload("01 Hunter.wav", song)[1]["existing"])  # the same file is not kept twice
        other = self.upload("01 Hunter.wav", self.song("Björk", "Homo/../genic", 2))[1]["path"]
        self.assertEqual(other, "Björk/Homo .. genic/01 Hunter (2).wav")  # another one never replaces it
        self.assertEqual(self.upload("x.wav", self.song())[1]["path"], "Unknown artist/x.wav")
        self.assertEqual(len(self.files()), 3)
        self.assertEqual(self.call("POST", "/scan")[0], 200)
        self.assertEqual(self.nd.calls, ["startScan"])

    def test_upload_refuses_what_is_not_music(self):
        self.assertEqual(self.upload("../../evil.sh", b"#!/bin/sh")[0], 400)
        self.assertEqual(self.upload("song.mp3", b"not a song")[0], 400)
        self.assertEqual(self.upload("", self.song())[0], 400)
        self.assertEqual(self.upload("../../../up.wav", self.song())[1]["path"], "Unknown artist/up.wav")
        self.assertEqual(self.upload("..\\..\\.hidden.wav", self.song())[1]["path"], "Unknown artist/hidden.wav")
        with socket.create_connection(self.srv.server_address, timeout=5) as s:  # gone in the middle of the file
            s.sendall(f"POST /upload?name=half.wav HTTP/1.1\r\nAuthorization: Bearer {TOKEN}\r\nContent-Length: 90000\r\n\r\n"
                      .encode() + self.song())
            s.shutdown(socket.SHUT_WR)
            self.assertIn(b" 400 ", s.recv(100))
        with socket.create_connection(self.srv.server_address, timeout=5) as s:
            s.sendall(b"POST /upload?name=a.wav HTTP/1.1\r\nContent-Length: 4\r\n\r\nabcd")
            self.assertIn(b" 401 ", s.recv(100))
        self.assertEqual(self.files(), ["Unknown artist/hidden.wav", "Unknown artist/up.wav"])


    def test_weekly_music(self):
        def run():  # as if a day went by
            self.store._x("UPDATE subscriptions SET last_run=0")
            self.worker.wake.set()

        def wait(ok):
            for _ in range(100):
                if ok():
                    return
                self.worker.wake.set()
                time.sleep(0.05)
            self.fail("nothing happened")

        def jobs():
            return self.call("GET", "/jobs")[1]["jobs"]

        def note():
            return self.call("GET", "/subscriptions")[1]["subscriptions"][0]["note"]

        song = {"source": weekly.SOURCE, "artist": "Muse", "title": "Uprising", "durationMs": 305000}
        self.call("POST", "/subscriptions", {"url": "https://listenbrainz.org/user/eve/", "intervalHours": 24})
        wait(lambda: note().startswith("No weekly playlist yet"))
        self.assertEqual(jobs(), [])
        self.week = ("Week 1", [song, {**song, "artist": "nonsense", "title": "nothing"}])
        run()
        wait(lambda: jobs() and jobs()[0]["finished"])  # the song without a sure match doesn't hold it up
        self.assertEqual((jobs()[0]["done"], jobs()[0]["failed"], jobs()[0]["review"]), (1, 1, 0))
        self.assertEqual(self.nd.playlists, {weekly.PLAYLIST: ["nd-Uprising"]})
        run()  # the same week again
        wait(lambda: self.store.subscriptions()[0]["last_run"] > 0)
        self.assertEqual(len(jobs()), 1)
        self.week = ("Week 2", [{**song, "title": "Starlight"}])
        run()
        wait(lambda: len(jobs()) == 2 and jobs()[0]["finished"])
        self.assertEqual(len(self.nd.playlists[weekly.PLAYLIST]), 1)  # replaced, not longer

    def test_database_of_an_older_version(self):
        path = f"{self.tmp.name}/old.sqlite"
        with sqlite3.connect(path) as db:
            db.execute("CREATE TABLE subscriptions (id INTEGER PRIMARY KEY, url TEXT, preset TEXT, playlist TEXT, "
                       "interval_hours REAL, last_run REAL DEFAULT 0)")
            db.execute("INSERT INTO subscriptions(url) VALUES('u')")
        for _ in range(2):
            self.assertEqual(Store(path).subscriptions()[0]["note"], "")


if __name__ == "__main__":
    unittest.main()
