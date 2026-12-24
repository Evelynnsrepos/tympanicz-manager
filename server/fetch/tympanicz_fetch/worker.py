# Background worker: takes queued items one at a time, expands playlists, resolves searches,
# downloads, then finishes jobs (Navidrome rescan + playlist sync) and runs due subscriptions.
import logging
import threading
import time

from . import matcher
from .importers import is_url
from .titles import tags_from_info
from .ytdlp_runner import Cancelled

log = logging.getLogger("fetch.worker")


class Worker(threading.Thread):
    def __init__(self, store, runner, subsonic=None):
        super().__init__(daemon=True, name="fetch-worker")
        self.store, self.runner, self.subsonic = store, runner, subsonic
        self.wake = threading.Event()

    def run(self):
        while True:
            try:
                self._subscriptions()
                item = self.store.next_item()
                if item:
                    self._process(item)
                    continue
                for job_id in self.store.unfinished_jobs_without_open_items():
                    self._finish(job_id)
            except Exception:  # never let one bad item stop the queue
                log.exception("worker loop")
            self.wake.wait(30)
            self.wake.clear()

    def _process(self, item):
        iid, job = item["id"], item["job_id"]
        try:
            known = item["video_id"] and self.store.track(item["video_id"])
            if known:  # playlist/subscription entries carry the id; no need to ask YouTube again
                self.store.update_item(iid, state="skipped", progress=1, artist=known["artist"], title=known["title"])
                return
            info = self._resolve(item)
            if info is None:
                return  # expanded into child items, or parked for review
            existing = self.store.track(info["id"])
            if existing:
                self.store.update_item(iid, state="skipped", progress=1, video_id=info["id"],
                                       artist=existing["artist"], title=existing["title"])
                return
            tags = tags_from_info(info)
            # Searches from a list/Spotify know the real artist and title; prefer them over YouTube's, also when the
            # video was picked by hand. Links never have an artist.
            if item["artist"] and item["title"]:
                tags.update(artist=item["artist"].split(",")[0].strip(), title=item["title"])
            self.store.update_item(iid, video_id=info["id"], artist=tags["artist"], title=tags["title"])
            tags, path = self.runner.download(
                info, item["preset"], bool(item["cut_non_music"]),
                on_progress=lambda f: self.store.update_item(iid, progress=round(f, 3)),
                is_cancelled=lambda: self.store.is_cancelled(job), tags=tags)
            self.store.add_track(info["id"], tags, path)
            self.store.update_item(iid, state="done", progress=1)
        except Cancelled:
            self.store.update_item(iid, state="cancelled")
        except Exception as e:
            log.warning("item %s failed: %s", iid, e)
            self.store.update_item(iid, state="failed", error=str(e)[:500])

    def _resolve(self, item):
        """Full yt-dlp info for the item, or None after expanding a playlist / parking for review."""
        source = item["source"] or ""
        if is_url(source):
            if not item["video_id"]:  # a pasted link might be a playlist or channel
                expanded = self.runner.expand(source)
                if expanded:
                    title, entries = expanded
                    self.store.expand_item(item, entries, item["playlist"] or title)
                    return None
            return self.runner.probe(source)
        want = {"artist": item["artist"], "title": item["title"], "durationMs": item["duration_ms"]}
        query = f"{item['artist']} - {item['title']}" if item["artist"] else item["title"]
        found = self.runner.search(query)
        best, score, ranked = matcher.best(want, found)
        if best is None or score < matcher.ACCEPT_SCORE:
            self.store.update_item(item["id"], state="review", candidates=[
                {**c, "score": round(s, 2)} for s, c in ranked[:5]])
            return None
        return self.runner.probe(best["url"])

    def choose(self, item_id, video_id):
        """User picked a review candidate: download that video for this item."""
        url = f"https://www.youtube.com/watch?v={video_id}"
        self.store.update_item(item_id, state="queued", source=url, video_id=video_id, candidates=None)
        self.wake.set()

    def _finish(self, job_id):
        note = ""
        pairs = self.store.playlist_tracks(job_id)
        if self.subsonic:
            try:
                self.subsonic.scan_and_wait()
                note = self._sync_playlists(pairs)
            except Exception as e:
                note = f"Navidrome: {e}"
        elif pairs:
            note = "No Navidrome configured, playlists not created"
        self.store.set_job_finished(job_id, note)

    def _sync_playlists(self, pairs):
        lists, missing = {}, 0
        for name, t in pairs:
            sid = t["server_id"] or self.subsonic.find_song(t["artist"], t["title"])
            if sid:
                if not t["server_id"]:
                    self.store.set_track_server_id(t["video_id"], sid)
                lists.setdefault(name, []).append(sid)
            else:
                missing += 1
        added = sum(self.subsonic.sync_playlist(name, ids) for name, ids in lists.items())
        note = f"{len(lists)} playlist(s) updated, {added} song(s) added"
        return note + (f", {missing} not found in Navidrome" if missing else "")

    def _subscriptions(self):
        now = time.time()
        for sub in self.store.due_subscriptions(now):
            self.store.mark_subscription_run(sub["id"], now)
            self.store.add_job(f"Subscription: {sub['playlist'] or sub['url']}", sub["preset"], False,
                               [{"source": sub["url"], "artist": "", "title": "", "playlist": sub["playlist"]}])
