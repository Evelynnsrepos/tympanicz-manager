# Takes one of the user's own music files over HTTP and puts it into the music folder as
# <Artist>/<Album>/<file name>, read from its tags. Never replaces a file that is there.
import filecmp
import os
import re
import shutil
import tempfile
import threading

import mutagen

# What Navidrome plays; the app offers the same types (FileSorter.cpp).
TYPES = {"mp3", "m4a", "m4b", "flac", "ogg", "oga", "opus", "wav", "aac", "wma", "aif", "aiff"}
MAX_SIZE = 4 * 1024 ** 3
CHUNK = 1024 * 1024
_placing = threading.Lock()  # two uploads of the same name must not take the same place


class UploadError(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


def receive(stream, length, name, music_dir):
    """Reads `length` bytes from stream. Returns {path, existing}, path relative to music_dir."""
    name = _safe(re.split(r"[/\\]", name)[-1])
    stem, ext = os.path.splitext(name)
    if not stem or ext[1:].lower() not in TYPES:
        raise UploadError(400, f"not a music file: {name or 'no name'}")
    if not 0 < length <= MAX_SIZE:
        raise UploadError(413 if length else 400, "file too large" if length else "empty file")
    tmp = None
    try:
        # In the music folder, so the finished file only has to be renamed; players skip names with a dot in front.
        fd, tmp = tempfile.mkstemp(prefix=".upload-", suffix=ext, dir=music_dir)
        with os.fdopen(fd, "wb") as f:
            if shutil.disk_usage(music_dir).free < length:
                raise UploadError(507, "the server's disk is full")
            left = length
            while left:
                data = stream.read(min(left, CHUNK))
                if not data:
                    raise UploadError(400, "the upload stopped halfway")
                f.write(data)
                left -= len(data)
        os.chmod(tmp, 0o644)
        folder = os.path.join(music_dir, *_folders(tmp, name))
        os.makedirs(folder, exist_ok=True)
        with _placing:
            path, existing = _place(tmp, folder, stem, ext)
        return {"path": os.path.relpath(path, music_dir), "existing": existing}
    except OSError as e:
        raise UploadError(507, f"could not save {name}: {e.strerror or 'connection lost'}")
    finally:
        if tmp and os.path.exists(tmp):
            os.remove(tmp)


def _place(tmp, folder, stem, ext):
    path, n = os.path.join(folder, stem + ext), 2
    while os.path.lexists(path):
        if os.path.isfile(path) and filecmp.cmp(tmp, path, shallow=False):
            return path, True
        path, n = os.path.join(folder, f"{stem} ({n}){ext}"), n + 1
    os.rename(tmp, path)
    return path, False


def _folders(path, name):
    try:
        audio = mutagen.File(path, easy=True)
    except mutagen.MutagenError:
        audio = None
    if audio is None:
        raise UploadError(400, f"not a music file: {name}")
    tags = audio.tags or {}

    def first(*keys):  # easy names, then the ones of WAV/AIFF (ID3) and WMA, which have no easy names
        for k in keys:
            value = tags.get(k) if hasattr(tags, "get") else None
            if value:
                text = _safe(str(value[0]))
                if text:
                    return text
        return ""

    artist = first("albumartist", "artist", "TPE2", "TPE1", "WM/AlbumArtist", "Author") or "Unknown artist"
    album = first("album", "TALB", "WM/AlbumTitle")
    return [artist, album] if album else [artist]


def _safe(text):
    """One file or folder name: no separators, no leading dots, at most 200 bytes, the ending kept."""
    text = re.sub(r'[/\\?%*:|"<>\x00-\x1f\x7f]+', " ", text)
    text = re.sub(r"\s+", " ", text).strip(". ")
    stem, ext = os.path.splitext(text)
    room = 200 - len(ext.encode())
    return stem.encode()[:room].decode(errors="ignore").rstrip() + ext if room > 0 else text[:50]
