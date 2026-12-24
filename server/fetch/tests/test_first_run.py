# Tests for the first start of a new server, against a small fake of Navidrome and Audiobookshelf.
import json
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer

from tympanicz_fetch import first_run


class Fake(BaseHTTPRequestHandler):
    def reply(self, status, body):
        self.send_response(status)
        self.end_headers()
        self.wfile.write(json.dumps(body).encode())

    def do_GET(self):
        s = self.server
        if self.path == "/status":
            self.reply(200, {"isInit": s.root is not None})
        elif self.path == "/api/libraries":
            self.reply(200, {"libraries": s.libraries})
        else:
            self.reply(200, {})

    def do_POST(self):
        s, body = self.server, json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        if self.path == "/auth/createAdmin":
            self.reply(403 if s.admin else 200, {})
            s.admin = s.admin or body
        elif self.path == "/init":
            s.root = body["newRoot"]
            self.reply(200, {})
        elif self.path == "/login":
            self.reply(200 if body == s.root else 401, {"user": {"accessToken": "t"}})
        elif self.path == "/api/libraries" and self.headers["Authorization"] == "Bearer t":
            s.libraries.append(body)
            self.reply(200, {})
        else:
            self.reply(404, {})

    def log_message(self, *_):
        pass


class FirstRun(unittest.TestCase):
    def setUp(self):
        self.server = HTTPServer(("127.0.0.1", 0), Fake)
        self.server.root, self.server.admin, self.server.libraries = None, None, []
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        self.url = f"http://127.0.0.1:{self.server.server_port}"

    def test_sets_up_once(self):
        for new in (True, False):
            self.assertEqual(first_run.setup_navidrome(self.url, "eve", 'pa"ss'), new)
            self.assertEqual(first_run.setup_audiobookshelf(self.url, "eve", 'pa"ss'), new)
        self.assertEqual(self.server.admin, {"username": "eve", "password": 'pa"ss'})
        self.assertEqual([lib["mediaType"] for lib in self.server.libraries], ["book", "podcast"])

    def test_leaves_another_login_alone(self):
        self.server.root = {"username": "someone", "password": "else"}
        self.assertFalse(first_run.setup_audiobookshelf(self.url, "eve", "pass"))
        self.assertEqual(self.server.libraries, [])


if __name__ == "__main__":
    unittest.main()
