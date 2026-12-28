# New music every week: reads the "Weekly Exploration" playlist that ListenBrainz makes for a user. Only used
# for a subscription to https://listenbrainz.org/user/<name>, which nobody has unless they add it.
# These playlists are public, so no login is needed and nothing but the name is sent.
import json
import re
import urllib.error
import urllib.parse
import urllib.request

API = "https://api.listenbrainz.org/1"
SOURCE = "weekly:"  # marks the items of such a job
PLAYLIST = "Weekly new music"
_USER = re.compile(r"https://(?:www\.)?listenbrainz\.org/user/([^/?#]+)/?(?:[?#].*)?$")
_ID = re.compile(r"[0-9a-f-]{36}")


def user_of(url):
    """The ListenBrainz name in a profile link, or None for any other link."""
    m = _USER.match(url or "")
    return urllib.parse.unquote(m[1]) if m else None


def _get(path):
    req = urllib.request.Request(API + path, headers={
        "User-Agent": "tympanicz-fetch/1.0 ( https://github.com/Evelynnsrepos/tympanicz-manager )"})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:
        raise RuntimeError("ListenBrainz doesn't know this name" if e.code == 404 else f"ListenBrainz: {e}") from e


def _is_weekly(playlist):
    meta = playlist
    for key in ("extension", "https://musicbrainz.org/doc/jspf#playlist", "additional_metadata", "algorithm_metadata"):
        meta = meta.get(key) or {}
    return meta.get("source_patch") == "weekly-exploration" or \
        (playlist.get("title") or "").startswith("Weekly Exploration")


def newest(user, get=_get):
    """(title, entries for a job) of the newest weekly playlist, or None when there is none yet."""
    path = f"/user/{urllib.parse.quote(user, safe='')}/playlists/createdfor?count=25"
    found = [p["playlist"] for p in get(path).get("playlists") or [] if _is_weekly(p["playlist"])]
    if not found:
        return None
    playlist = max(found, key=lambda p: p.get("date") or "")
    mbid = _ID.findall(playlist["identifier"])[-1]
    tracks = get(f"/playlist/{mbid}")["playlist"].get("track") or []
    return playlist["title"], [{"source": SOURCE, "artist": t.get("creator") or "", "title": t["title"],
                                "durationMs": t.get("duration")} for t in tracks if t.get("title")]
