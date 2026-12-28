# Audiobooks that somebody asks for in the Tympanicz app. The app puts tags on the ebook in Audiobookshelf, this
# makes the audiobook and answers in another tag, which the app shows. Taking the first tag off again stops it.
import shutil
from pathlib import Path

from programs import Stopped

WANTED = "make-audiobook"
ALL = WANTED + ":all"                  # every chapter, not only while listening
CONTINUE = WANTED + ":continue:"       # <audiobook id>:<chapters made>:<chapters>: go on where a computer stopped
STATE = WANTED + ":state:"             # making|ready|done:<made>:<chapters>:<audiobook id>:<seconds>:<whole>, or failed:<why>


class Asked:
    def __init__(self, maker):
        self.maker, self.shelf = maker, maker.shelf

    def tags(self, ebook):
        item = self.shelf.item(ebook)
        return (item["media"].get("tags") or []) if item else []

    def stopped(self, book):
        if "asked" not in book:
            return False
        try:
            return WANTED not in self.tags(book["asked"])
        except OSError:   # can't tell while Audiobookshelf restarts
            return False

    def tell(self, ebook, state, last=False):
        """Puts the state on the ebook, unless it was stopped meanwhile. last: nothing more is going to happen."""
        tags = self.tags(ebook)
        if WANTED not in tags or STATE + state in tags and not last:
            return
        keep = [t for t in tags if not t.startswith(STATE) and not (last and (t == WANTED or t.startswith(WANTED + ":")))]
        self.shelf.set_tags(ebook, keep + [STATE + state])

    def report(self, book, phase, made=None):
        if "asked" not in book:
            return
        count, made = len(book["chapters"]), book["next"] if made is None else made
        seconds = whole = 0
        item = self.shelf.item(book["id"]) if "id" in book else None
        if item:
            seconds = item["media"]["duration"] or 0
            chars = [sum(map(len, c["sentences"])) for c in book["chapters"]]
            whole = seconds * sum(chars) / max(1, sum(chars[:len(item["media"]["audioFiles"])]))
        self.tell(book["asked"], f"{phase}:{made}:{count}:{book.get('id', '')}:{seconds:.0f}:{whole:.0f}", phase == "done")

    def file_of(self, item):
        """The ebook file. Only one inside the library folder, whatever Audiobookshelf says."""
        file = item["media"].get("ebookFile")
        if not file:
            raise RuntimeError("this book has no ebook file")
        library = self.maker.library.resolve()
        path = Path(file["metadata"]["path"]).resolve()
        if not path.is_file():   # the same folder can have another name in Audiobookshelf's container
            path = (library / item["relPath"] / file["metadata"]["relPath"]).resolve()
        if library not in path.parents or not path.is_file():
            raise RuntimeError("Read4U on the server can't see this ebook's folder")
        return path

    def begin(self, ebook, key):
        item = self.shelf.item(ebook)
        tags, about = item["media"].get("tags") or [], item["media"]["metadata"]
        if WANTED not in tags:
            return
        known = {"asked": ebook, "all": ALL in tags, "title": about.get("title") or "", "author": about.get("authorName") or ""}
        print(f"{known['title']}: asked for in the app")
        self.report({**known, "chapters": [], "next": 0}, "making")
        file = self.file_of(item)
        started = next((t for t in tags if t.startswith(CONTINUE)), None)
        if not started:
            self.maker.begin(file, key, known)
            return
        audiobook, made, count = started[len(CONTINUE):].split(":")
        there = self.shelf.item(audiobook)
        got = self.maker.extract(file)
        if not there or len(got["chapters"]) != int(count):
            raise RuntimeError("the audiobook that was started can't be continued here, make a new one")
        about = there["media"]["metadata"]
        self.maker.save(key, {**known, "file": file.name, "title": about.get("title") or known["title"], "lang": got["lang"],
                              "chapters": got["chapters"], "next": int(made), "folder": there["relPath"], "id": audiobook})

    def drop(self, key):
        (self.maker.data / f"{key}.json").unlink(missing_ok=True)
        shutil.rmtree(self.maker.library / ".read4u" / key, ignore_errors=True)

    def step(self, ebook, key):
        """True when something was made."""
        if not (self.maker.data / f"{key}.json").exists():
            self.begin(ebook, key)
            return True
        book = self.maker.load(key)
        if not book.get("all") and ALL in self.tags(ebook):   # they want the rest after all
            book["all"] = True
            self.maker.save(key, book)
        if "id" in book:
            self.report(book, "ready")
        made = self.maker.go_on(key, book)
        after = self.maker.load(key)
        if "chapters" in after:
            if "id" in after:
                self.report(after, "ready")
        elif "id" in book and self.shelf.item(book["id"]):
            self.report(book, "done")
            self.drop(key)
        else:
            self.tell(ebook, "failed:the audiobook was deleted", last=True)
            self.drop(key)
        return made

    def look(self):
        try:
            wanted = self.shelf.tagged(WANTED)
        except OSError:
            return False   # Audiobookshelf may only be restarting
        for path in list(self.maker.data.glob("ask-*.json")):
            if path.stem[4:] not in wanted:
                print(f"{self.maker.load(path.stem).get('title', path.stem)}: stopped")
                self.drop(path.stem)
        for ebook in wanted:
            key = f"ask-{ebook}"

            def work():
                try:
                    return self.step(ebook, key)
                except Stopped:
                    print("stopped")
                    self.drop(key)
                except OSError:
                    raise   # tried again
                except (RuntimeError, ValueError, KeyError) as e:
                    self.tell(ebook, f"failed:{str(e)[:200]}", last=True)
                    self.drop(key)
                return False
            if self.maker.attempt(ebook, key, work):
                return True
        return False
