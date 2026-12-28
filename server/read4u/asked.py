# Audiobooks that somebody asks for in the Tympanicz app. The app puts tags on the ebook in Audiobookshelf, this
# makes the audiobook and answers in another tag, which the app shows. Taking the first tag off again stops it.
import json
import shutil
from pathlib import Path

from programs import Stopped, run

PRESET = "preset:"                     # before the name of a preset: a voice per language and a quality
WANTED = "make-audiobook"
ALL = WANTED + ":all"                  # every chapter, not only while listening
CONTINUE = WANTED + ":continue:"       # <audiobook id>:<chapters made>:<chapters>: go on where a computer stopped
PAUSE = WANTED + ":pause"              # wait; the chapter goes on where it is once this is gone
VOICE = WANTED + ":voice:"             # <the name of a voice in Read4U, or preset:<name>>, for what isn't made yet
VOICES = WANTED + ":voices:"           # our answer: the names to choose from, with | between them
STATE = WANTED + ":state:"             # making|ready|paused|done:<made>:<chapters>:<audiobook id>:<seconds>:<whole>, or failed:<why>


class Asked:
    def __init__(self, maker):
        self.maker, self.shelf = maker, maker.shelf
        self.voices = []
        self.presets = {}   # name: the languages it can speak here

    def tags(self, ebook):
        item = self.shelf.item(ebook)
        return (item["media"].get("tags") or []) if item else []

    def stopped(self, book):
        if "asked" not in book:
            return False
        try:
            tags = self.tags(book["asked"])
            return WANTED not in tags or PAUSE in tags or self.chosen(tags) != book.get("voice", "")
        except OSError:   # can't tell while Audiobookshelf restarts
            return False

    @staticmethod
    def chosen(tags):
        return next((t[len(VOICE):] for t in tags if t.startswith(VOICE)), "")

    def voice(self, book):
        """The voice to speak with, empty = Read4U's own choice, also when it doesn't know the one that was chosen."""
        voice = book.get("voice", "")
        return voice if voice in self.choices(book["lang"]) else ""

    def choices(self, lang=None):
        """What a book can be read with, presets first. lang: only those that can speak it."""
        return [PRESET + name for name, langs in self.presets.items() if (lang in langs if lang else langs)] + self.voices

    def ask_voices(self):
        """Those set up in Read4U (config.toml in its data folder) whose engine is installed."""
        try:
            info = json.loads(run(["r4u", "info"]))
            can = ["kokoro", *info.get("engines", [])]
            self.voices = [v["label"] for v in info["voices"] if v["engine"] in can and "|" not in v["label"]]
            engines = {v["label"]: v["engine"] for v in info["voices"]}
            presets = {p["name"]: [lang for lang, v in p["voices"].items() if engines.get(v, v.partition(":")[0]) in can]
                       for p in info.get("book_presets", [])}   # an older Read4U has none, and doesn't know --preset
            self.presets = {name: langs for name, langs in presets.items() if langs}
        except (RuntimeError, OSError, ValueError, KeyError):
            pass   # an old one: no choice

    def tell(self, ebook, state, last=False, lang=None):
        """Puts the state on the ebook, unless it was stopped meanwhile. last: nothing more is going to happen."""
        choices = self.choices(lang)
        tags = self.tags(ebook)
        if WANTED not in tags:
            return
        if last:
            new = [t for t in tags if t != WANTED and not t.startswith(WANTED + ":")]
        else:
            new = [t for t in tags if not t.startswith((STATE, VOICES))] + [VOICES + "|".join(choices)] * bool(choices)
        new.append(STATE + state)
        if sorted(new) != sorted(tags):
            self.shelf.set_tags(ebook, new)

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
        self.tell(book["asked"], f"{phase}:{made}:{count}:{book.get('id', '')}:{seconds:.0f}:{whole:.0f}", phase == "done", book.get("lang"))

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
        known = {"asked": ebook, "all": ALL in tags, "title": about.get("title") or "", "author": about.get("authorName") or "",
                 "voice": self.chosen(tags)}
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
        # Uncut: begun by an app from before long chapters were cut.
        chapters = next((c for c in (got["chapters"], got["uncut"]) if len(c) == int(count)), None)
        if not there or not chapters:
            raise RuntimeError("the audiobook that was started can't be continued here, make a new one")
        about = there["media"]["metadata"]
        self.maker.save(key, {**known, "file": file.name, "title": about.get("title") or known["title"], "lang": got["lang"],
                              "chapters": chapters, "next": int(made), "folder": there["relPath"], "id": audiobook})

    def drop(self, key):
        (self.maker.data / f"{key}.json").unlink(missing_ok=True)
        shutil.rmtree(self.maker.library / ".read4u" / key, ignore_errors=True)

    def step(self, ebook, key):
        """True when something was made."""
        tags = self.tags(ebook)
        begun = (self.maker.data / f"{key}.json").exists()
        if PAUSE in tags:
            if begun:
                self.report(self.maker.load(key), "paused")
            else:
                self.tell(ebook, "paused:0:0::0:0")
            return False
        if not self.choices():
            self.ask_voices()
        if not begun:
            self.begin(ebook, key)
            return True
        book = self.maker.load(key)
        now = {"all": book.get("all") or ALL in tags, "voice": self.chosen(tags)}   # they may want the rest after all
        if now != {"all": book.get("all"), "voice": book.get("voice", "")}:
            book.update(now)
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
                    if WANTED in self.tags(ebook):   # only paused, or another voice
                        return True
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
