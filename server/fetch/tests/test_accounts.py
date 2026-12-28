# Tests for making accounts on Audiobookshelf and Navidrome for a new person, against small fakes of both.
import json
import threading
import unittest
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, HTTPServer

from tympanicz_fetch.accounts import Accounts
from tympanicz_fetch.api import make_server
from tympanicz_fetch.first_run import call


class Fake(BaseHTTPRequestHandler):
    """Both services at once; `users` is {name: password}, and a token is "t-<name>"."""

    def reply(self, status, body):
        self.send_response(status)
        self.end_headers()
        self.wfile.write(json.dumps(body).encode())

    def admin(self):
        return self.headers["Authorization"] == "Bearer t-owner"

    def do_GET(self):
        self.reply(200 if self.admin() else 403, {"users": [{"username": u} for u in self.server.users]})

    def do_POST(self):
        users, body = self.server.users, json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        name = body.get("username") or body.get("userName")
        if self.path in ("/login", "/auth/login"):
            ok = users.get(name) == body["password"]
            self.reply(200 if ok else 401, {"token": f"t-{name}", "user": {"accessToken": f"t-{name}"}} if ok else {})
        elif not self.admin() or name in users:
            self.reply(400, {})
        else:
            self.server.made.append(body)
            users[name] = body["password"]
            self.reply(200, {})

    def log_message(self, *_):
        pass


class AccountsTest(unittest.TestCase):
    def serve(self, server):
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        return f"http://127.0.0.1:{server.server_port}"

    def setUp(self):
        self.services = [HTTPServer(("127.0.0.1", 0), Fake) for _ in range(2)]
        for s in self.services:
            s.users, s.made = {"owner": "owner's own"}, []
        self.accounts = Accounts(*map(self.serve, self.services), "owner", "owner's own", "fetch-token")

    def test_new_person(self):
        got = self.accounts.logins("anna", "long password")
        self.assertEqual(set(got["logins"]), {"abs", "music"})  # not the downloader
        self.assertEqual(got["logins"]["abs"], {"server": "http://localhost:13378", "username": "anna", "password": "long password"})
        self.assertEqual(got["taken"], [])
        self.assertEqual(self.services[0].made[0]["type"], "user")
        self.assertFalse(self.services[1].made[0]["isAdmin"])
        self.assertEqual(self.accounts.logins("anna", "long password"), got)  # there already, with this password
        self.assertEqual(len(self.services[0].made), 1)

    def test_owner_gets_everything(self):
        got = self.accounts.logins("owner", "owner's own")
        self.assertEqual(got["logins"]["fetch"], {"server": "http://localhost:8765", "token": "fetch-token"})
        self.assertEqual(self.services[0].made + self.services[1].made, [])

    def test_name_of_somebody_else(self):
        for name in ("owner", "Owner"):
            got = self.accounts.logins(name, "a guess, 10+")
            self.assertNotIn("abs", got["logins"])
            self.assertIn("Audiobookshelf", got["taken"])
            self.assertNotIn("fetch", got["logins"])
        self.assertEqual(self.services[0].users, {"owner": "owner's own"})

    def test_one_service_away(self):
        self.accounts.abs = "http://127.0.0.1:9"
        self.assertEqual(set(self.accounts.logins("anna", "long password")["logins"]), {"music"})

    def test_only_with_its_own_token(self):
        url = self.serve(make_server("127.0.0.1", 0, "app-token", None, None, "/", ("sync-token", self.accounts.logins)))
        anna = {"username": "anna", "password": "long password"}
        with self.assertRaises(urllib.error.HTTPError) as e:
            call(f"{url}/accounts", anna, "app-token")
        self.assertEqual(e.exception.code, 401)
        self.assertEqual(set(call(f"{url}/accounts", anna, "sync-token")["logins"]), {"abs", "music"})
        with self.assertRaises(urllib.error.HTTPError):  # and that one opens nothing else
            call(f"{url}/presets", token="sync-token")
        off = self.serve(make_server("127.0.0.1", 0, "app-token", None, None, "/"))
        with self.assertRaises(urllib.error.HTTPError) as e:
            call(f"{off}/accounts", anna, "app-token")
        self.assertEqual(e.exception.code, 404)


if __name__ == "__main__":
    unittest.main()
