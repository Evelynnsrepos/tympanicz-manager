# End-to-end test of the API + worker with a fake yt-dlp runner and fake Navidrome (no network, no downloads).
import json
import socket
import tempfile
import threading
import time
import unittest
import urllib.request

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

    def scan_and_wait(self):
        pass

    def find_song(self, artist, title):
        return f"nd-{title}"

    def sync_playlist(self, name, ids):
        self.playlists.setdefault(name, []).extend(ids)
        return len(ids)


class Service(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.store = Store(f"{self.tmp.name}/db.sqlite")
        self.nd = FakeSubsonic()
        self.worker = Worker(self.store, FakeRunner(), self.nd)
        self.worker.start()
        self.srv = make_server("127.0.0.1", 0, TOKEN, self.store, self.worker)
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


if __name__ == "__main__":
    unittest.main()
