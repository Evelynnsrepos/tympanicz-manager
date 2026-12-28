# Tests for audiobooks asked for in the app (asked.py): the tags on the ebook, stopping in the middle, going on
# where a computer stopped. Read4U and ffmpeg are fakes; Audiobookshelf is a dictionary of books.
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).parent.parent))
import asked  # noqa: E402
import make_books  # noqa: E402
import programs  # noqa: E402
from asked import CONTINUE, PAUSE, STATE, VOICE, VOICES, WANTED  # noqa: E402

LONG = ["word " * 400]
CHAPTERS = [{"title": t, "sentences": LONG} for t in ("Preface", "One", "Two", "Three")]


class FakeShelf:
    """The ebook is "e", audiobooks are "a:<folder>". Every chapter lasts two hours."""
    def __init__(self, library):
        self.library, self.place = library, None
        self.ebook_tags = ["Fantasy"]

    def tagged(self, tag):
        return ["e"] if tag in self.ebook_tags else []

    def set_tags(self, id, tags):
        assert id == "e"
        self.ebook_tags = tags

    def find(self, folder):
        return "a:" + folder

    def item(self, id):
        if id == "e":
            file = {"metadata": {"path": "/elsewhere/Ann/Tale/x.epub", "relPath": "x.epub"}}
            return {"relPath": "Ann/Tale", "media": {"tags": list(self.ebook_tags), "ebookFile": file,
                                                    "metadata": {"title": "Tale", "authorName": "Ann"}}}
        folder = self.library / id[2:]
        if not folder.is_dir():
            return None
        files = [{}] * len(list(folder.glob("*.m*")))
        return {"relPath": id[2:], "media": {"audioFiles": files, "duration": 7200 * len(files), "metadata": {"title": "Tale"}},
                "userMediaProgress": self.place}

    def fix_chapters(self, item):
        pass


class Requests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.library = root / "books"
        (self.library / "Ann" / "Tale").mkdir(parents=True)
        (self.library / "Ann" / "Tale" / "x.epub").write_text("x")
        (root / "pdfs").mkdir()
        self.shelf, self.spoken, self.at_chapter = FakeShelf(self.library), [], lambda title: None
        self.voices, self.presets, self.cut = [], [], ()
        self.maker = make_books.Maker(root / "pdfs", self.library, root / "data", self.shelf)
        for module in (make_books, asked):
            patch = mock.patch.object(module, "run", self.run_fake)
            patch.start()
            self.addCleanup(patch.stop)

    def run_fake(self, args, input=None, stopped=None, said=None):
        if args[1] == "extract":
            return json.dumps({"title": "x", "lang": "en", "chapters": CHAPTERS}).encode()
        if args[0] == "ffmpeg":
            Path(args[-1]).write_bytes(input)
            return b""
        if args[1] == "info":
            return json.dumps({"engines": ["pocket"], "voices": [{"label": n, "engine": e} for n, e in (("fast", "kokoro"), ("slow", "voxcpm"), ("mine", "pocket"))],
                               "book_presets": self.presets}).encode()
        self.voices.append(next((args[args.index(o) + 1] for o in ("--voice", "--preset") if o in args), ""))
        self.at_chapter(args[-1])
        if stopped():
            raise programs.Stopped(*self.cut)
        self.spoken.append(args[-1])
        return input

    def look(self, times=1):
        for _ in range(times):
            self.maker.look()

    def state(self):
        return [t[len(STATE):] for t in self.shelf.ebook_tags if t.startswith(STATE)]

    def files(self):
        return sorted(p.name for p in self.library.rglob("*.m*"))

    def test_as_you_listen_until_it_is_whole(self):
        self.look(2)
        self.assertEqual(self.spoken, [])
        self.shelf.ebook_tags.append(WANTED)
        self.look(3)
        self.assertEqual(self.files(), ["001 - Preface.mp3", "002 - One.mp3"])
        self.assertEqual(self.state(), ["ready:2:4:a:Ann/Tale (audiobook):14400:28800"])
        self.shelf.place = {"currentTime": 14000, "isFinished": False}
        self.look(3)
        self.shelf.place = {"currentTime": 21000, "isFinished": False}
        self.look(4)
        self.assertEqual(self.spoken, ["Preface", "One", "Two", "Three"])
        self.assertEqual(self.state(), ["done:4:4:a:Ann/Tale (audiobook):28800:28800"])
        self.assertEqual([t for t in self.shelf.ebook_tags if not t.startswith(STATE)], ["Fantasy"])
        self.shelf.ebook_tags = [WANTED]   # once more
        self.look()
        self.assertEqual(self.spoken[4:], ["Preface", "One"])

    def test_stop_before_the_first_part_leaves_nothing(self):
        self.shelf.ebook_tags.append(WANTED)

        def stop(title):
            if title == "One":
                self.shelf.ebook_tags = ["Fantasy"]
        self.at_chapter = stop
        self.look(3)
        self.assertEqual(self.spoken, ["Preface"])
        self.assertEqual(self.files(), [])
        self.assertEqual(self.shelf.ebook_tags, ["Fantasy"])
        self.assertEqual(list(self.maker.data.iterdir()), [])

    def test_the_rest_after_all(self):
        self.shelf.ebook_tags.append(WANTED)
        self.look(2)
        self.assertEqual(self.spoken, ["Preface", "One"])
        self.shelf.ebook_tags = ["Fantasy", WANTED, WANTED + ":all"]   # the app takes the state off when it asks again
        self.look(4)
        self.assertEqual(self.spoken, ["Preface", "One", "Two", "Three"])
        self.assertTrue(self.state()[0].startswith("done:4:4:"))

    def test_presets(self):
        self.presets = [{"name": "night", "voices": {"en": "fast", "de": "slow"}}, {"name": "best", "voices": {"en": "voxcpm:x", "de": "pocket:y"}},
                        {"name": "heavy", "voices": {"en": "slow"}}]
        self.shelf.ebook_tags += [WANTED, VOICE + "preset:night"]
        self.look(2)
        self.assertEqual(self.voices, ["night", "night"])
        self.assertIn(VOICES + "preset:night|fast|mine", self.shelf.ebook_tags)   # the others can't speak English here
        self.shelf.ebook_tags = [WANTED, WANTED + ":all", VOICE + "preset:best"]
        self.look()
        self.assertEqual(self.voices[2:], [""])

    def test_pause_and_go_on(self):
        self.shelf.ebook_tags.append(WANTED)

        def pause(title):
            if title == "One" and self.spoken == ["Preface"]:
                self.shelf.ebook_tags.append(PAUSE)
        self.at_chapter = pause
        self.look(4)
        self.assertEqual(self.spoken, ["Preface"])
        self.assertTrue(self.state()[0].startswith("paused:"))
        self.shelf.ebook_tags.remove(PAUSE)
        self.at_chapter = lambda title: None
        self.look(2)
        self.assertEqual(self.spoken, ["Preface", "One"])   # what was finished is not made again
        self.shelf.ebook_tags.append(PAUSE)
        self.shelf.place = {"currentTime": 14000, "isFinished": False}
        self.look(3)
        self.assertEqual(self.spoken, ["Preface", "One"])
        self.assertEqual(self.state(), ["paused:2:4:a:Ann/Tale (audiobook):14400:28800"])
        self.shelf.ebook_tags.remove(PAUSE)
        self.look(2)
        self.assertEqual(self.spoken, ["Preface", "One", "Two"])

    def test_another_voice_from_here_on(self):
        self.shelf.ebook_tags += [WANTED, VOICE + "mine"]

        def change(title):
            if title == "One" and len(self.voices) == 2:
                self.shelf.ebook_tags = [t for t in self.shelf.ebook_tags if not t.startswith(VOICE)] + [VOICE + "fast"]
        self.at_chapter = change
        self.look(4)
        self.assertEqual(self.voices, ["mine", "mine", "fast"])
        self.assertIn(VOICES + "fast|mine", self.shelf.ebook_tags)   # the engine of "slow" isn't installed
        self.shelf.ebook_tags = [WANTED, VOICE + "from another computer"]
        self.shelf.place = {"currentTime": 14000, "isFinished": False}
        self.look(3)
        self.assertEqual(self.voices[3:], [""])

    def test_stop_later_keeps_what_is_made(self):
        self.shelf.ebook_tags.append(WANTED)
        self.look(2)
        self.shelf.ebook_tags = []
        self.shelf.place = {"currentTime": 14000, "isFinished": False}
        self.look(3)
        self.assertEqual(self.spoken, ["Preface", "One"])
        self.assertEqual(len(self.files()), 2)

    def test_goes_on_where_a_computer_stopped(self):
        folder = self.library / "Ann" / "Tale (audiobook)"
        folder.mkdir()
        for name in ("001 Preface.m4a", "002 One.m4a"):
            (folder / name).write_text("x")
        self.shelf.ebook_tags += [WANTED, CONTINUE + "a:Ann/Tale (audiobook):2:4"]
        # The id has colons only in this fake.
        self.shelf.ebook_tags[-1] = CONTINUE + "b:2:4"
        real = self.shelf.item
        self.shelf.item = lambda id: real("a:Ann/Tale (audiobook)" if id == "b" else id)
        self.shelf.place = {"currentTime": 14000, "isFinished": False}
        self.look(3)
        self.assertEqual(self.spoken, ["Two"])
        self.assertTrue((folder / "003 - Two.mp3").exists())
        self.assertTrue(self.state()[0].startswith("ready:3:4:b:"))

    def test_says_why_it_failed(self):
        (self.library / "Ann" / "Tale" / "x.epub").unlink()
        self.shelf.ebook_tags.append(WANTED)
        self.look()
        self.assertEqual(self.state(), ["failed:Read4U on the server can't see this ebook's folder"])
        self.assertNotIn(WANTED, self.shelf.ebook_tags)

    def test_a_program_ends_when_it_is_stopped(self):
        with mock.patch.object(programs, "LISTEN", 0.05):
            with self.assertRaises(programs.Stopped):
                programs.run(["sleep", "30"], input=b"x", stopped=lambda: True)
            self.assertEqual(programs.run(["sh", "-c", "sleep 0.2; cat"], input=b"x" * 300000, stopped=lambda: False), b"x" * 300000)
        with self.assertRaises(RuntimeError):
            programs.run(["false"])


if __name__ == "__main__":
    unittest.main()
