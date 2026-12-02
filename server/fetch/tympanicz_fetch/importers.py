# Turns user input into download entries: pasted links/searches, playlist-list files, Spotify exports.
# An entry is {source, artist, title, durationMs, playlist}; source is a URL or empty (search by artist/title).
import csv
import io

from .titles import split_line

SPOTIFY_FORMAT = "tympanicz-import/1"


def is_url(text):
    return text.startswith(("http://", "https://"))


def parse_lines(text, playlist=None):
    """Plain text / CSV. Each line: a link, 'Artist - Title', or CSV 'artist,title[,playlist]'.
    '#playlist: Name' starts a new playlist for the lines after it; other '#' lines are comments."""
    entries = []
    for raw in io.StringIO(text or ""):
        line = raw.strip()
        if not line:
            continue
        if line.lower().startswith("#playlist:"):
            playlist = line.split(":", 1)[1].strip() or None
            continue
        if line.startswith("#"):
            continue
        if is_url(line):
            entries.append({"source": line, "artist": "", "title": "", "durationMs": None, "playlist": playlist})
            continue
        artist, title = split_line(line)
        if not artist and "," in line:
            cols = next(csv.reader([line]))
            if len(cols) >= 2:
                artist, title = cols[0].strip(), cols[1].strip()
                if len(cols) >= 3 and cols[2].strip():
                    entries.append(_search(artist, title, cols[2].strip()))
                    continue
        entries.append(_search(artist, title, playlist))
    return entries


def _search(artist, title, playlist, duration_ms=None):
    return {"source": "", "artist": artist, "title": title, "durationMs": duration_ms, "playlist": playlist}


def parse_spotify(doc):
    """Reads the JSON written by tools/spotify-export. Raises ValueError on anything else."""
    if not isinstance(doc, dict) or doc.get("format") != SPOTIFY_FORMAT:
        raise ValueError(f"not a {SPOTIFY_FORMAT} file")
    entries = []
    for pl in doc.get("playlists") or []:
        name = str(pl.get("name") or "Spotify")
        for t in pl.get("tracks") or []:
            title = str(t.get("title") or "").strip()
            if not title:
                continue
            artists = t.get("artists") or []
            entries.append(_search(", ".join(map(str, artists)), title, name, t.get("durationMs")))
    return entries
