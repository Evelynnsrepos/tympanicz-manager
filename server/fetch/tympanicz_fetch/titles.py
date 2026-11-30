# Turns YouTube metadata into clean music tags: artist, title, album.
# YouTube Music "song" uploads already carry tags; plain videos get "Artist - Title" parsed from the title.
import re

# Noise that video titles add around the song name.
_JUNK = re.compile(
    r"\s*[\(\[]\s*(official\s*(music\s*)?(video|audio|lyric(s)?\s*video|visuali[sz]er)|"
    r"lyric(s)?(\s*video)?|audio|hd|hq|4k|mv|m/v|video\s*oficial|visuali[sz]er)\s*[\)\]]",
    re.IGNORECASE,
)
_SEPARATORS = (" - ", " – ", " — ", " | ", " ~ ")
_TOPIC = re.compile(r"\s*-\s*Topic$", re.IGNORECASE)
_VEVO = re.compile(r"VEVO$", re.IGNORECASE)


def clean_title(title):
    """Strips "(Official Video)" style noise and extra whitespace."""
    return re.sub(r"\s{2,}", " ", _JUNK.sub("", title or "")).strip(" -")


def clean_channel(channel):
    """'Artist - Topic' / 'ArtistVEVO' -> 'Artist'."""
    return _VEVO.sub("", _TOPIC.sub("", channel or "")).strip()


def tags_from_info(info):
    """Returns {artist, title, album} for a yt-dlp info dict."""
    artist = info.get("artist") or ""
    if not artist and info.get("artists"):
        artist = ", ".join(info["artists"])
    title = info.get("track") or ""
    album = info.get("album") or ""
    if not (artist and title):
        raw = clean_title(info.get("title") or "")
        for sep in _SEPARATORS:
            if sep in raw:
                left, right = raw.split(sep, 1)
                artist, title = artist or left.strip(), title or right.strip()
                break
        else:
            title = title or raw
            artist = artist or clean_channel(info.get("channel") or info.get("uploader") or "")
    return {
        "artist": artist.strip() or "Unknown Artist",
        "title": clean_title(title) or info.get("id", "Unknown"),
        "album": album.strip() or "Singles",
    }


def split_line(line):
    """'Artist - Title' -> ('Artist', 'Title'); anything else -> ('', line)."""
    for sep in _SEPARATORS:
        if sep in line:
            left, right = line.split(sep, 1)
            return left.strip(), right.strip()
    return "", line.strip()
