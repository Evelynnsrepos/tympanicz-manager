# The little that Read4U on the server needs from Audiobookshelf: where the listener is in a book, the chapter
# list after a chapter was added, tags for asked.py, and taking back "finished" when there is more to hear.
import base64
import json
import urllib.error
import urllib.parse
import urllib.request


class Shelf:
    def __init__(self, url, user, password):
        self.url, self.login = url.rstrip("/"), {"username": user, "password": password}
        self.token = ""

    def _send(self, method, path, body, token):
        headers = {"Content-Type": "application/json", "x-return-tokens": "true"}
        if token:
            headers["Authorization"] = f"Bearer {token}"
        data = None if body is None else json.dumps(body).encode()
        with urllib.request.urlopen(urllib.request.Request(self.url + path, data, headers, method=method), timeout=30) as r:
            raw = r.read()
        return json.loads(raw) if raw[:1] in (b"{", b"[") else {}

    def call(self, method, path, body=None):
        """Raises OSError when the server can't be reached or refuses."""
        for fresh in (False, True):
            if fresh or not self.token:   # tokens run out after a while
                self.token = self._send("POST", "/login", self.login, "")["user"]["accessToken"]
            try:
                return self._send(method, path, body, self.token)
            except urllib.error.HTTPError as e:
                if e.code != 401 or fresh:
                    raise

    def tagged(self, tag):
        """The ids of all books with this tag."""
        filter = urllib.parse.quote(base64.b64encode(tag.encode()).decode(), safe="")
        return [item["id"] for library in self.call("GET", "/api/libraries")["libraries"] if library["mediaType"] == "book"
                for item in self.call("GET", f"/api/libraries/{library['id']}/items?limit=0&minified=1&filter=tags.{filter}")["results"]]

    def set_tags(self, id, tags):
        self.call("PATCH", f"/api/items/{id}/media", {"tags": tags})

    def find(self, folder):
        """The id of the book in this folder of a library, or None while Audiobookshelf hasn't seen it."""
        for library in self.call("GET", "/api/libraries")["libraries"]:
            if library["mediaType"] == "book":
                for item in self.call("GET", f"/api/libraries/{library['id']}/items?limit=0")["results"]:
                    if item["relPath"] == folder:
                        return item["id"]
        return None

    def item(self, id):
        """The book with its files and the listener's place (`userMediaProgress`), or None if it was deleted."""
        try:
            return self.call("GET", f"/api/items/{id}?expanded=1&include=progress")
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return None
            raise

    def fix_chapters(self, item):
        """Audiobookshelf makes the chapter list from the files only when a book is new."""
        files = sorted(item["media"]["audioFiles"], key=lambda f: f["index"])
        if len(files) < 2 or len(files) == len(item["media"]["chapters"]):
            return
        chapters, start = [], 0
        for n, f in enumerate(files):
            title = f["metaTags"].get("tagTitle") or f"{n + 1}"
            chapters.append({"id": n, "start": start, "end": start + f["duration"], "title": title})
            start += f["duration"]
        self.call("POST", f"/api/items/{item['id']}/chapters", {"chapters": chapters})

    def go_on_at(self, id, seconds, duration):
        """The end of the made part is not the end of the book."""
        path = f"/api/me/progress/{id}"
        self.call("PATCH", path, {"isFinished": False})   # this alone puts the place back to the start
        self.call("PATCH", path, {"currentTime": seconds, "duration": duration, "progress": seconds / duration})
