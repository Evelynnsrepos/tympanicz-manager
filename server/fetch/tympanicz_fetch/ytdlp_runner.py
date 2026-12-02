# Everything that talks to yt-dlp: expanding playlists, searching, and downloading one song
# with a format preset, clean tags, a square cover and optional SponsorBlock non-music removal.
import os
import subprocess

import yt_dlp
from yt_dlp.postprocessor import PostProcessor

from .titles import tags_from_info

PRESETS = {
    "opus": {"label": "Best audio (Opus)", "codec": "opus", "quality": "0"},
    "m4a": {"label": "Compatible (M4A/AAC)", "codec": "m4a", "quality": "0"},
    "mp3": {"label": "MP3 320", "codec": "mp3", "quality": "320"},
}
DEFAULT_PRESET = "opus"
# Crops YouTube's 16:9 thumbnails to a square cover.
_SQUARE = "crop='if(gt(ih,iw),iw,ih)':'if(gt(iw,ih),ih,iw)'"


class Cancelled(Exception):
    pass


class Runner:
    def __init__(self, music_dir, cookies=None):
        self.music_dir = music_dir
        self.cookies = cookies

    def _base(self):
        opts = {"quiet": True, "no_warnings": True, "noprogress": True, "ignoreerrors": False}
        if self.cookies and os.path.exists(self.cookies):
            opts["cookiefile"] = self.cookies
        return opts

    def expand(self, url):
        """Returns (playlist_title, [{url, id, title, duration, channel}]) for a playlist/channel/album,
        or None for a single video."""
        with yt_dlp.YoutubeDL({**self._base(), "extract_flat": "in_playlist"}) as ydl:
            info = ydl.extract_info(url, download=False)
        if info.get("_type") not in ("playlist", "multi_video"):
            return None
        entries = []
        for e in _flatten(info.get("entries") or []):
            vid = e.get("id")
            if vid:
                entries.append({"url": e.get("url") or f"https://www.youtube.com/watch?v={vid}", "id": vid,
                                "title": e.get("title"), "duration": e.get("duration"),
                                "channel": e.get("channel") or e.get("uploader")})
        return info.get("title") or "YouTube playlist", entries

    def search(self, query, count=6):
        """Flat YouTube search results for a query."""
        with yt_dlp.YoutubeDL({**self._base(), "extract_flat": True}) as ydl:
            info = ydl.extract_info(f"ytsearch{count}:{query}", download=False)
        return [{"url": e.get("url") or f"https://www.youtube.com/watch?v={e['id']}", "id": e["id"],
                 "title": e.get("title"), "duration": e.get("duration"),
                 "channel": e.get("channel") or e.get("uploader")}
                for e in info.get("entries") or [] if e.get("id")]

    def probe(self, url):
        """Full metadata for one video, without downloading."""
        with yt_dlp.YoutubeDL(self._base()) as ydl:
            return ydl.extract_info(url, download=False)

    def download(self, info, preset, cut_non_music=False, on_progress=None, is_cancelled=None, tags=None):
        """Downloads a probed video into music_dir/<Artist>/<Album>/<Title>.<ext>.
        Returns (tags, file_path)."""
        p = PRESETS.get(preset) or PRESETS[DEFAULT_PRESET]
        tags = tags or tags_from_info(info)
        # yt-dlp's metadata/filename step reads these fields.
        info.update({"artist": tags["artist"], "artists": [tags["artist"]], "track": tags["title"],
                     "album": tags["album"]})

        def hook(d):
            if is_cancelled and is_cancelled():
                raise Cancelled()
            if on_progress and d.get("status") == "downloading":
                total = d.get("total_bytes") or d.get("total_bytes_estimate") or 0
                if total:
                    on_progress(min(d.get("downloaded_bytes", 0) / total, 1.0))

        pps = []
        if cut_non_music:
            pps += [{"key": "SponsorBlock", "categories": ["music_offtopic"], "when": "after_filter"},
                    {"key": "ModifyChapters", "remove_sponsor_segments": ["music_offtopic"]}]
        pps += [
            {"key": "FFmpegThumbnailsConvertor", "format": "jpg", "when": "before_dl"},
            {"key": "FFmpegExtractAudio", "preferredcodec": p["codec"], "preferredquality": p["quality"]},
            {"key": "FFmpegMetadata", "add_metadata": True, "add_chapters": False},
            {"key": "EmbedThumbnail"},
        ]
        opts = {
            **self._base(),
            "format": "bestaudio[ext=m4a]/bestaudio" if p["codec"] == "m4a" else "bestaudio/best",
            "outtmpl": os.path.join(self.music_dir, "%(artist)s", "%(album)s", "%(track)s.%(ext)s"),
            "writethumbnail": True,
            "postprocessors": pps,
            "progress_hooks": [hook],
            "overwrites": True,
        }
        with yt_dlp.YoutubeDL(opts) as ydl:
            ydl.add_post_processor(SquareCover(ydl), when="before_dl")
            ydl.process_info(info)
        path = info.get("filepath") or (info.get("requested_downloads") or [{}])[0].get("filepath")
        return tags, path


class SquareCover(PostProcessor):
    """Crops the downloaded thumbnail to a square before it is embedded as the cover."""

    def run(self, info):
        for t in info.get("thumbnails") or []:
            path = t.get("filepath")
            if path and os.path.exists(path):
                tmp = path + ".square.jpg"
                subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", path, "-vf", _SQUARE, "-q:v", "2", tmp],
                               check=True)
                os.replace(tmp, path)
        return [], info


def _flatten(entries):
    """Channel pages nest tabs (Videos, Shorts) as playlists; yield the videos."""
    for e in entries:
        if e and e.get("_type") == "playlist":
            yield from _flatten(e.get("entries") or [])
        elif e:
            yield e
