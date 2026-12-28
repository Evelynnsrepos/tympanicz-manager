# SQLite state for the fetch service: jobs, their items, downloaded tracks and subscriptions.
# One connection shared behind a lock; every public method is a short transaction.
import json
import sqlite3
import threading
import time

SCHEMA = """
CREATE TABLE IF NOT EXISTS jobs (
  id INTEGER PRIMARY KEY, label TEXT, preset TEXT, cut_non_music INTEGER DEFAULT 0,
  cancelled INTEGER DEFAULT 0, finished INTEGER DEFAULT 0, note TEXT DEFAULT '', created REAL);
CREATE TABLE IF NOT EXISTS items (
  id INTEGER PRIMARY KEY, job_id INTEGER, pos REAL, source TEXT, artist TEXT, title TEXT,
  duration_ms INTEGER, playlist TEXT, state TEXT DEFAULT 'queued', progress REAL DEFAULT 0,
  error TEXT DEFAULT '', video_id TEXT, candidates TEXT);
CREATE INDEX IF NOT EXISTS items_job ON items(job_id);
CREATE TABLE IF NOT EXISTS tracks (
  video_id TEXT PRIMARY KEY, artist TEXT, title TEXT, album TEXT, file TEXT, server_id TEXT);
CREATE TABLE IF NOT EXISTS subscriptions (
  id INTEGER PRIMARY KEY, url TEXT, preset TEXT, playlist TEXT, interval_hours REAL, last_run REAL DEFAULT 0,
  note TEXT DEFAULT '');
"""
# Item states: queued, working, review, done, skipped (already had it), failed, cancelled, expanded (a playlist link
# that was replaced by one item per song).
OPEN_STATES = ("queued", "working")


class Store:
    def __init__(self, path):
        self._db = sqlite3.connect(path, check_same_thread=False)
        self._db.row_factory = sqlite3.Row
        self._lock = threading.Lock()
        with self._lock, self._db:
            self._db.executescript(SCHEMA)
            if "note" not in [r["name"] for r in self._db.execute("PRAGMA table_info(subscriptions)")]:
                self._db.execute("ALTER TABLE subscriptions ADD COLUMN note TEXT DEFAULT ''")  # made by an older version
            # A restart interrupts downloads; queue them again.
            self._db.execute("UPDATE items SET state='queued', progress=0 WHERE state='working'")

    def _q(self, sql, args=()):
        with self._lock, self._db:
            return [dict(r) for r in self._db.execute(sql, args)]

    def _x(self, sql, args=()):
        with self._lock, self._db:
            return self._db.execute(sql, args).lastrowid

    # jobs
    def add_job(self, label, preset, cut_non_music, entries):
        with self._lock, self._db:
            job = self._db.execute(
                "INSERT INTO jobs(label, preset, cut_non_music, created) VALUES(?,?,?,?)",
                (label, preset, int(bool(cut_non_music)), time.time())).lastrowid
            self._db.executemany(
                "INSERT INTO items(job_id,pos,source,artist,title,duration_ms,playlist) VALUES(?,?,?,?,?,?,?)",
                [(job, i, e["source"], e["artist"], e["title"], e.get("durationMs"), e.get("playlist"))
                 for i, e in enumerate(entries)])
        return job

    def jobs(self, limit=100):
        return self._q("""SELECT j.*, COUNT(i.id) AS total,
            SUM(i.state IN ('done','skipped')) AS done, SUM(i.state='failed') AS failed,
            SUM(i.state='review') AS review, SUM(i.state IN ('queued','working')) AS open
            FROM jobs j LEFT JOIN items i ON i.job_id=j.id AND i.state!='expanded'
            GROUP BY j.id ORDER BY j.id DESC LIMIT ?""", (limit,))

    def job(self, job_id):
        rows = self._q("SELECT * FROM jobs WHERE id=?", (job_id,))
        return rows[0] if rows else None

    def has_job(self, label):
        return bool(self._q("SELECT 1 FROM jobs WHERE label=? LIMIT 1", (label,)))

    def items(self, job_id):
        return self._q("SELECT * FROM items WHERE job_id=? AND state!='expanded' ORDER BY pos", (job_id,))

    def cancel_job(self, job_id):
        self._x("UPDATE jobs SET cancelled=1 WHERE id=?", (job_id,))
        self._x("UPDATE items SET state='cancelled' WHERE job_id=? AND state IN ('queued','review')", (job_id,))

    def retry_job(self, job_id):
        self._x("UPDATE jobs SET cancelled=0, finished=0 WHERE id=?", (job_id,))
        self._x("UPDATE items SET state='queued', error='', progress=0 WHERE job_id=? AND state IN "
                "('failed','cancelled')", (job_id,))

    def set_job_finished(self, job_id, note=""):
        self._x("UPDATE jobs SET finished=1, note=? WHERE id=?", (note, job_id))

    def unfinished_jobs_without_open_items(self):
        return [r["id"] for r in self._q("""SELECT j.id FROM jobs j WHERE j.finished=0 AND NOT EXISTS
            (SELECT 1 FROM items i WHERE i.job_id=j.id AND i.state IN ('queued','working','review'))""")]

    # items
    def next_item(self):
        rows = self._q("""SELECT i.*, j.preset, j.cut_non_music FROM items i JOIN jobs j ON j.id=i.job_id
            WHERE i.state='queued' AND j.cancelled=0 ORDER BY i.job_id, i.pos LIMIT 1""")
        if not rows:
            return None
        self.update_item(rows[0]["id"], state="working")
        return rows[0]

    def item(self, item_id):
        rows = self._q("SELECT * FROM items WHERE id=?", (item_id,))
        return rows[0] if rows else None

    def update_item(self, item_id, **fields):
        if "candidates" in fields and not isinstance(fields["candidates"], (str, type(None))):
            fields["candidates"] = json.dumps(fields["candidates"])
        cols = ", ".join(f"{k}=?" for k in fields)
        self._x(f"UPDATE items SET {cols} WHERE id=?", (*fields.values(), item_id))

    def expand_item(self, item, entries, playlist):
        """Replaces a playlist-link item with one item per song, keeping queue order."""
        with self._lock, self._db:
            self._db.execute("UPDATE items SET state='expanded' WHERE id=?", (item["id"],))
            n = max(len(entries), 1)
            self._db.executemany(
                "INSERT INTO items(job_id,pos,source,artist,title,duration_ms,playlist,video_id) "
                "VALUES(?,?,?,?,?,?,?,?)",
                [(item["job_id"], item["pos"] + i / n, e["url"], "", e.get("title") or "",
                  None, playlist, e.get("id")) for i, e in enumerate(entries)])

    def review_items(self):
        rows = self._q("SELECT * FROM items WHERE state='review' ORDER BY job_id, pos")
        for r in rows:
            r["candidates"] = json.loads(r["candidates"] or "[]")
        return rows

    def is_cancelled(self, job_id):
        rows = self._q("SELECT cancelled FROM jobs WHERE id=?", (job_id,))
        return bool(rows and rows[0]["cancelled"])

    # tracks we already own
    def track(self, video_id):
        rows = self._q("SELECT * FROM tracks WHERE video_id=?", (video_id,))
        return rows[0] if rows else None

    def add_track(self, video_id, tags, file):
        self._x("INSERT OR REPLACE INTO tracks(video_id,artist,title,album,file) VALUES(?,?,?,?,?)",
                (video_id, tags["artist"], tags["title"], tags["album"], file))

    def set_track_server_id(self, video_id, server_id):
        self._x("UPDATE tracks SET server_id=? WHERE video_id=?", (server_id, video_id))

    def playlist_tracks(self, job_id):
        """[(playlist, track row)] for finished items of a job, in queue order."""
        rows = self._q("""SELECT i.playlist, t.* FROM items i JOIN tracks t ON t.video_id=i.video_id
            WHERE i.job_id=? AND i.state IN ('done','skipped') AND i.playlist IS NOT NULL AND i.playlist!=''
            ORDER BY i.pos""", (job_id,))
        return [(r.pop("playlist"), r) for r in rows]

    # subscriptions
    def subscriptions(self):
        return self._q("SELECT * FROM subscriptions ORDER BY id")

    def add_subscription(self, url, preset, playlist, interval_hours):
        return self._x("INSERT INTO subscriptions(url,preset,playlist,interval_hours) VALUES(?,?,?,?)",
                       (url, preset, playlist, interval_hours))

    def delete_subscription(self, sub_id):
        self._x("DELETE FROM subscriptions WHERE id=?", (sub_id,))

    def due_subscriptions(self, now):
        return self._q("SELECT * FROM subscriptions WHERE last_run + interval_hours*3600 <= ?", (now,))

    def set_subscription_note(self, sub_id, note):
        self._x("UPDATE subscriptions SET note=? WHERE id=?", (note, sub_id))

    def mark_subscription_run(self, sub_id, now):
        self._x("UPDATE subscriptions SET last_run=? WHERE id=?", (now, sub_id))
