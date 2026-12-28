# Watches /pdfs and turns every PDF, EPUB, Word, HTML or text file into an audiobook with chapters, using
# Read4U's `r4u` program. The beginning goes into the Audiobookshelf library first; the next chapters are
# made when the listener gets close to them (or all at once with READ4U_WHOLE_BOOK=yes). Books that somebody
# asks for in the app come from asked.py.
import base64
import hashlib
import json
import os
import re
import sys
import time
from pathlib import Path

import spoken
from asked import PRESET, Asked
from parts import Part
from programs import Stopped, run
from shelf import Shelf

KINDS = {".pdf", ".epub", ".docx", ".html", ".htm", ".txt"}
EVERY = 30          # seconds between looks
RETRY = 3600        # seconds before a file that failed gets another try
AHEAD = 3600        # seconds that are always ready ahead of the listener
AT_END = 30         # seconds before the end that count as having heard everything
SHORT = 1500        # characters; a shorter chapter is not a real one yet (a dedication, a title page)
# What comes before chapter one. The same list as MadeBook::firstPart in the app.
FRONT = re.compile(
    r"^(start|cover|half ?title|title ?page|frontispiece|front ?matter|copyright|colophon|imprint|contents|"
    r"table of contents|dedication|epigraph|praise|also by|about|foreword|preface|introduction|prologue|"
    r"acknowledge?ments?|author.?s note|note|translator.?s note|list of|umschlag|titelseite|titel|impressum|inhalt|"
    r"inhaltsverzeichnis|widmung|motto|danksagung|vorwort|vorbemerkung|geleitwort|einleitung|einführung|prolog)\b", re.I)


def safe(name, fallback=""):
    """A title or author as a folder name."""
    return re.sub(r'[\s\x00-\x1f/\\:*?"<>|]+', " ", name).strip(" .")[:120].strip(" .") or fallback


def free(folder):
    """The folder, or the same with a number when there is a book already."""
    n, out = 2, folder
    while out.exists():
        n, out = n + 1, folder.with_name(f"{folder.name} ({n})")
    return out


def split_long(chapters):
    """Cuts chapters of more than about an hour into parts of half an hour, as the app does (MadeBook::Text::splitLong)."""
    out = []
    for c in chapters:
        total = sum(map(len, c["sentences"]))
        if total <= 60000:
            out.append(c)
            continue
        parts, at, cut = -(-total // 30000), 0, [[]]
        for s in c["sentences"]:
            end = total * len(cut) // parts
            if len(cut) < parts and at >= end and (not cut[-1][-1].strip() or at >= end + 3000):
                cut.append([])
            cut[-1].append(s)
            at += len(s)
        out += [{**c, "title": c["title"] and f"{c['title']}, part {n}", "sentences": p} for n, p in enumerate(cut, 1)]
    return out


def first_part(chapters, title):
    """How many chapters to make right away: everything up to and including the first real one."""
    for n, c in enumerate(chapters, 1):
        name = c["title"].strip()
        if name and name.lower() != title.lower() and not FRONT.match(name) and sum(map(len, c["sentences"])) >= SHORT:
            return n
    return min(2, len(chapters))


class Maker:
    """One JSON file per book in `data` remembers its text, its folder and how far it is made."""

    def __init__(self, source, library, data, shelf, whole=False):
        self.source, self.library, self.data, self.shelf, self.whole = source, library, data, shelf, whole
        self.before, self.failed = set(), {}
        self.asked = Asked(self)
        data.mkdir(parents=True, exist_ok=True)

    def save(self, key, book):
        part = self.data / f"{key}.part"
        part.write_text(json.dumps(book, ensure_ascii=False))
        part.replace(self.data / f"{key}.json")

    def load(self, key):
        return json.loads((self.data / f"{key}.json").read_text())

    def speak(self, book, n, folder):
        """Chapter n as an mp3. Written under a hidden name first, so a half-finished one never counts."""
        chapter, count = book["chapters"][n], len(book["chapters"])
        out = folder / f"{n + 1:03d} - {safe(chapter['title'], 'Chapter')[:80]}.mp3"
        if out.exists():
            return
        print(f"{book['title']}: chapter {n + 1} of {count}")
        part = folder / ".part.mp3"
        said, voice = [], self.asked.voice(book)
        before = Part(folder, n, voice, chapter)
        text = "\n".join(chapter["sentences"][before.next:]) + "\n"
        chosen = ["--preset", voice.removeprefix(PRESET)] if voice.startswith(PRESET) else ["--voice", voice] if voice else []
        args = ["--lang", book["lang"], *chosen, *([] if before.next else ["--title", chapter["title"]])]
        try:
            wav = run(["r4u", "synth", "--raw", "--wav", "--timing", *args], input=text.encode(),
                      stopped=(lambda: self.asked.stopped(book)) if "asked" in book else None, said=said)
        except Stopped as e:
            before.keep(e.out, e.said)
            raise
        whole = before.whole(wav, said)
        if not whole:
            before.drop()
            self.speak(book, n, folder)
            return
        wav, lines = whole
        tags = {"title": chapter["title"], "album": book["title"], "artist": book["author"], "track": f"{n + 1}/{count}"}
        meta = [x for k, v in tags.items() for x in ("-metadata", f"{k}={v}")]
        run(["ffmpeg", "-y", "-loglevel", "error", "-i", "pipe:0", *meta, "-b:a", "96k", str(part)], input=wav)
        out.with_suffix(".lrc").write_text(spoken.lrc(lines, chapter, wav), encoding="utf-8")   # first, so it is there with the audio
        part.replace(out)
        before.drop()

    def extract(self, file):
        got = json.loads(run(["r4u", "extract", str(file), "--cover"]))
        got["chapters"] = [c for c in got["chapters"] if any(s.strip() for s in c["sentences"])]
        if not got["chapters"]:
            raise RuntimeError("there is no text in it (a scan?)")
        got["uncut"] = got["chapters"]
        got["chapters"] = split_long(got["chapters"])
        return got

    def begin(self, file, key, known=None):
        """A new file: its first part, then into the library in one step. `known`: what is known about a book
        that was asked for (title, author, asked, all)."""
        known = known or {}
        # Audiobookshelf skips folders that start with a dot. What is there from an interrupted try is kept.
        work = self.library / ".read4u" / key
        work.mkdir(parents=True, exist_ok=True)
        got = self.extract(file)
        chapters = got["chapters"]
        title = safe(known.get("title") or got["title"], safe(file.stem, "Book"))
        # /pdfs/<Author>/<file> names the author; otherwise what the file itself says.
        if known:
            author = safe(known["author"] or got.get("author") or "")
        else:
            author = file.parent.name if file.parent != self.source else safe(got.get("author") or "")
        book = {**known, "file": file.name if known else str(file.relative_to(self.source)), "title": title, "author": author,
                "lang": got["lang"], "chapters": chapters, "next": first_part(chapters, title)}
        for n in range(book["next"]):
            self.asked.report(book, "making", n)
            self.speak(book, n, work)
        if got.get("cover"):
            (work / "cover.jpg").write_bytes(base64.b64decode(got["cover"]))
        target = self.library / author / title
        # The ebook it was asked for usually has that folder. Audiobookshelf shows the folder as the title.
        target = free(target.with_name(f"{title} (audiobook)") if known and target.exists() else target)
        target.parent.mkdir(exist_ok=True)
        if self.asked.stopped(book):
            raise Stopped
        book["folder"] = str(target.relative_to(self.library))
        work.rename(target)
        self.save(key, book)
        print(f"{book['file']}: ready to listen, in {target}")

    def go_on(self, key, book):
        """The next chapter of a book that is not whole yet, if it is time. True when it made one."""
        folder = self.library / book["folder"]
        more = book["next"] < len(book["chapters"])
        if not folder.is_dir():   # deleted or moved: leave it alone
            self.save(key, {"file": book["file"]})
            return False
        if more and (self.whole or book.get("all")):
            self.speak(book, book["next"], folder)
            book["next"] += 1
            self.save(key, book)
            return True
        # shortcut: only follows the login in tympanicz.conf, not other people on this Audiobookshelf. Ask for
        # everybody's progress when a family shares one server.
        if "id" not in book:
            book["id"] = self.shelf.find(book["folder"])
            if not book["id"]:
                return False
            self.save(key, book)
        item = self.shelf.item(book["id"])
        if not item:
            self.save(key, {"file": book["file"]})
            return False
        if len(item["media"]["audioFiles"]) < book["next"]:   # the last chapter hasn't been noticed yet
            return False
        self.shelf.fix_chapters(item)
        place, length = item.get("userMediaProgress") or {}, item["media"]["duration"]
        if "stopped" in book:
            self.shelf.go_on_at(book["id"], book.pop("stopped"), length)
            self.save(key, book)
            return False
        if not more:
            self.save(key, {"file": book["file"]})   # whole
            return False
        at = place.get("currentTime") or 0
        finished = place.get("isFinished")
        # Marked as finished by hand somewhere in the middle: they are done with it.
        if not at or at < length - (AT_END if finished else AHEAD):
            return False
        self.speak(book, book["next"], folder)
        book["next"] += 1
        if finished:
            book["stopped"] = at
        self.save(key, book)
        return True

    def attempt(self, name, key, work):
        """Runs one step. A failure waits an hour and never stops the other books."""
        if time.monotonic() < self.failed.get(key, 0):
            return False
        try:
            return work()
        except (RuntimeError, OSError, ValueError, KeyError) as e:
            print(f"{name}: that did not work, trying again later: {e}", file=sys.stderr)
            # Audiobookshelf may only be restarting; a file that can't be read stays that way for longer.
            self.failed[key] = time.monotonic() + (EVERY * 4 if isinstance(e, OSError) else RETRY)
            return False

    def look(self):
        """One step: books that are being listened to first, then a new file. True when there may be more to do."""
        for path in sorted(self.data.glob("*.json")):
            book = json.loads(path.read_text())
            if "chapters" in book and "asked" not in book and self.attempt(book["file"], path.stem, lambda: self.go_on(path.stem, book)):
                return True
        if self.asked.look():
            return True
        now = {}
        for file in sorted(self.source.rglob("*")):
            if file.suffix.lower() in KINDS and not file.name.startswith(".") and file.is_file():
                s = file.stat()
                stamp = f"{file.relative_to(self.source)}|{s.st_size}|{int(s.st_mtime)}"
                now[hashlib.sha256(stamp.encode()).hexdigest()[:16]] = file
        # One that wasn't there or was different last time may still be copying.
        settled, self.before = self.before, set(now)
        for key, file in now.items():
            if key in settled and not (self.data / f"{key}.json").exists():
                if self.attempt(file.name, key, lambda: self.begin(file, key) or True):
                    return True
        return False


def main():
    env = os.environ
    shelf = Shelf(env["ABS_URL"], env["ABS_USER"], env["ABS_PASSWORD"])
    maker = Maker(Path("/pdfs"), Path("/audiobooks"), Path("/data/books"), shelf, env.get("READ4U_WHOLE_BOOK") == "yes")
    print("Waiting for files in the PDF folder")
    while True:
        if not maker.look():
            time.sleep(EVERY)


if __name__ == "__main__":
    main()
