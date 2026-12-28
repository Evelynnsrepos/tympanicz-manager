# Minimal Subsonic API client for Navidrome: rescan the library, find downloaded songs, create/update playlists.
import hashlib
import json
import secrets
import time
import urllib.parse
import urllib.request


class SubsonicError(Exception):
    pass


class Subsonic:
    def __init__(self, url, user, password):
        self.url, self.user, self.password = url.rstrip("/"), user, password

    def call(self, method, **params):
        salt = secrets.token_hex(6)
        token = hashlib.md5((self.password + salt).encode()).hexdigest()
        query = {"u": self.user, "t": token, "s": salt, "v": "1.16.1", "c": "tympanicz-fetch", "f": "json"}
        query.update({k: v for k, v in params.items() if v is not None})
        # POSTed as a form (OpenSubsonic formPost) so long playlists don't overflow the URL.
        data = urllib.parse.urlencode(query, doseq=True).encode()
        with urllib.request.urlopen(f"{self.url}/rest/{method}", data=data, timeout=30) as r:
            body = json.load(r)["subsonic-response"]
        if body.get("status") != "ok":
            raise SubsonicError(body.get("error", {}).get("message", "request failed"))
        return body

    def ping(self):
        self.call("ping")

    def scan_and_wait(self, timeout=900):
        self.call("startScan")
        end = time.time() + timeout
        while time.time() < end:
            time.sleep(3)
            if not self.call("getScanStatus").get("scanStatus", {}).get("scanning"):
                return
        raise SubsonicError("library scan timed out")

    def find_song(self, artist, title):
        """Navidrome song id for a downloaded track, or None."""
        found = self.call("search3", query=title, songCount=25, artistCount=0, albumCount=0)
        songs = found.get("searchResult3", {}).get("song", [])
        title_l, artist_l = title.lower(), artist.lower()
        for s in songs:
            if (s.get("title") or "").lower() == title_l and artist_l in (s.get("artist") or "").lower():
                return s["id"]
        for s in songs:  # tags can differ slightly (feat. credits); title alone is the fallback
            if (s.get("title") or "").lower() == title_l:
                return s["id"]
        return None

    def replace_playlist(self, name, song_ids):
        """The playlist holds exactly these songs afterwards. One of the user's own with that name is never touched."""
        ours = "Filled by Tympanicz every week"
        mine = next((p for p in self.call("getPlaylists").get("playlists", {}).get("playlist", [])
                     if p.get("name") == name and p.get("comment") == ours), None)
        if mine:
            self.call("createPlaylist", playlistId=mine["id"], songId=song_ids)
        else:
            made = self.call("createPlaylist", name=name, songId=song_ids)
            self.call("updatePlaylist", playlistId=made["playlist"]["id"], comment=ours)
        return len(song_ids)

    def sync_playlist(self, name, song_ids):
        """Creates the playlist or appends songs it doesn't contain yet, keeping order."""
        existing = next((p for p in self.call("getPlaylists").get("playlists", {}).get("playlist", [])
                         if p.get("name") == name), None)
        if existing is None:
            self.call("createPlaylist", name=name, songId=song_ids)
            return len(song_ids)
        have = {e["id"] for e in self.call("getPlaylist", id=existing["id"]).get("playlist", {}).get("entry", [])}
        new = [s for s in dict.fromkeys(song_ids) if s not in have]
        if new:
            self.call("updatePlaylist", playlistId=existing["id"], songIdToAdd=new)
        return len(new)
