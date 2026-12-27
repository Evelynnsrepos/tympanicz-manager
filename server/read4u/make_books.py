# Watches /pdfs and turns every PDF, EPUB, Word, HTML or text file into an audiobook with chapters, using
# Read4U's `r4u` program. A finished book moves into the Audiobookshelf library in one step.
import base64
import hashlib
import json
import re
import subprocess
import sys
import time
from pathlib import Path

KINDS = {".pdf", ".epub", ".docx", ".html", ".htm", ".txt"}
EVERY = 30          # seconds between looks
RETRY = 3600        # seconds before a file that failed gets another try


def run(args, **kw):
    r = subprocess.run(args, capture_output=True, **kw)
    if r.returncode:
        lines = r.stderr.decode(errors="replace").strip().splitlines()
        raise RuntimeError(lines[-1] if lines else f"{args[0]} stopped ({r.returncode})")
    return r.stdout


def safe(name, fallback=""):
    """A title or author as a folder name."""
    return re.sub(r'[\s\x00-\x1f/\\:*?"<>|]+', " ", name).strip(" .")[:120].strip(" .") or fallback


def free(folder):
    """The folder, or the same with a number when there is a book already."""
    n, out = 2, folder
    while out.exists():
        n, out = n + 1, folder.with_name(f"{folder.name} ({n})")
    return out


def speak(chapter, lang, tags, out):
    """One chapter as an mp3. Written under another name first, so a half-finished one never counts."""
    part = out.with_name("part.mp3")
    text = "\n".join(chapter["sentences"]) + "\n"
    wav = run(["r4u", "synth", "--raw", "--wav", "--lang", lang, "--title", chapter["title"]], input=text.encode())
    meta = [x for k, v in tags.items() for x in ("-metadata", f"{k}={v}")]
    run(["ffmpeg", "-y", "-loglevel", "error", "-i", "pipe:0", *meta, "-b:a", "96k", str(part)], input=wav)
    part.replace(out)


def make(file, source, shelf):
    book = json.loads(run(["r4u", "extract", str(file), "--cover"]))
    chapters = [c for c in book["chapters"] if any(s.strip() for s in c["sentences"])]
    if not chapters:
        raise RuntimeError("there is no text in it (a scan?)")
    title = safe(book["title"], safe(file.stem, "Book"))
    # /pdfs/<Author>/<file> names the author; otherwise what the file itself says.
    author = file.parent.name if file.parent != source else safe(book.get("author") or "")
    # Audiobookshelf skips folders that start with a dot. What is there from an interrupted try is kept.
    work = shelf / ".read4u" / hashlib.sha256(repr(stamp(file, source)).encode()).hexdigest()[:16]
    work.mkdir(parents=True, exist_ok=True)
    for n, chapter in enumerate(chapters, 1):
        out = work / f"{n:03d} - {safe(chapter['title'], 'Chapter')[:80]}.mp3"
        if not out.exists():
            print(f"{title}: chapter {n} of {len(chapters)}")
            tags = {"title": chapter["title"], "album": title, "artist": author, "track": f"{n}/{len(chapters)}"}
            speak(chapter, book["lang"], tags, out)
    if book.get("cover"):
        (work / "cover.jpg").write_bytes(base64.b64decode(book["cover"]))
    target = free(shelf / author / title)
    target.parent.mkdir(exist_ok=True)
    work.rename(target)
    return target


def stamp(file, source):
    s = file.stat()
    return [str(file.relative_to(source)), s.st_size, int(s.st_mtime)]


def look(source, shelf, done_file, before, failed):
    """One round. `before`: the stamps of the last round, so a file that is still being copied waits.
    Returns this round's stamps."""
    done = json.loads(done_file.read_text()) if done_file.exists() else []
    now = []
    for file in sorted(source.rglob("*")):
        if file.suffix.lower() not in KINDS or file.name.startswith(".") or not file.is_file():
            continue
        s = stamp(file, source)
        now.append(s)
        if s in done or s not in before or time.monotonic() < failed.get(repr(s), 0):
            continue
        try:
            print(f"{s[0]}: finished, in {make(file, source, shelf)}")
        except (RuntimeError, OSError, ValueError, KeyError) as e:
            print(f"{s[0]}: that did not work, trying again in an hour: {e}", file=sys.stderr)
            failed[repr(s)] = time.monotonic() + RETRY
            continue
        done.append(s)
        part = done_file.with_suffix(".part")
        part.write_text(json.dumps(done))
        part.replace(done_file)
    return now


def main():
    source, shelf, done_file = Path("/pdfs"), Path("/audiobooks"), Path("/data/made.json")
    print("Waiting for files in the PDF folder")
    before, failed = [], {}
    while True:
        before = look(source, shelf, done_file, before, failed)
        time.sleep(EVERY)


if __name__ == "__main__":
    main()
