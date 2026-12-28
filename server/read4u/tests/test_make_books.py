# Tests for the audiobook folder watcher, with Read4U, ffmpeg and Audiobookshelf replaced by small fakes.
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).parent.parent))
import make_books  # noqa: E402
import spoken  # noqa: E402

LONG = ["word " * 400]


class FakeShelf:
    """Every chapter lasts two hours."""
    def __init__(self, library):
        self.library, self.place, self.calls = library, None, []

    def find(self, folder):
        self.folder = self.library / folder
        return "id"

    def item(self, _id):
        files = [{}] * len(list(self.folder.glob("*.mp3")))
        return {"media": {"audioFiles": files, "duration": 7200 * len(files)}, "userMediaProgress": self.place}

    def tagged(self, tag):
        return []

    def fix_chapters(self, item):
        self.calls.append(len(item["media"]["audioFiles"]))

    def go_on_at(self, _id, seconds, duration):
        self.place = {"currentTime": seconds, "isFinished": False}


class MakeBooks(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.source, self.library = root / "pdfs", root / "books"
        self.source.mkdir()
        self.library.mkdir()
        self.spoken, self.break_at, self.said = [], None, []
        self.book = {"title": "A/B: Tale", "lang": "en", "author": "Ann", "cover": "aGk=", "chapters": [
            {"title": "Preface", "sentences": LONG}, {"title": "Empty", "sentences": [""]},
            {"title": "One", "sentences": LONG}, {"title": "Two", "sentences": LONG},
            {"title": "Three", "sentences": LONG}]}
        self.shelf = FakeShelf(self.library)
        self.maker = make_books.Maker(self.source, self.library, root / "data", self.shelf)
        patch = mock.patch.object(make_books, "run", self.run_fake)
        patch.start()
        self.addCleanup(patch.stop)

    def run_fake(self, args, input=None, stopped=None, said=None):
        if args[1] == "extract":
            return json.dumps(self.book).encode()
        if args[0] == "ffmpeg":
            Path(args[-1]).write_bytes(input)
            return b""
        if args[-1] == self.break_at:
            raise RuntimeError("no voice")
        self.spoken.append(args[-1])
        said.extend(self.said)
        return input

    def look(self, times=1):
        for _ in range(times):
            self.maker.look()

    def files(self):
        return sorted(str(p.relative_to(self.library)) for p in self.library.rglob("*") if p.is_file())

    def test_beginning_first_then_as_you_listen(self):
        (self.source / "x.pdf").write_text("x")
        self.look()
        self.assertEqual(self.files(), [])   # may still be copying
        self.look(5)
        self.assertEqual(self.files(), [f"Ann/A B Tale/{f}" for f in (
            "001 - Preface.lrc", "001 - Preface.mp3", "002 - One.lrc", "002 - One.mp3", "cover.jpg")])
        self.shelf.place = {"currentTime": 100, "isFinished": False}
        self.look(3)
        self.assertEqual(self.spoken, ["Preface", "One"])   # still far from the end
        self.shelf.place = {"currentTime": 12000, "isFinished": False}
        self.look(3)
        self.assertEqual(self.spoken, ["Preface", "One", "Two"])
        self.shelf.place = {"currentTime": 3 * 7200 - 5, "isFinished": True}   # heard all there was
        self.look(3)
        self.assertEqual(self.spoken[-1], "Three")
        self.assertEqual(self.shelf.place, {"currentTime": 3 * 7200 - 5, "isFinished": False})
        self.assertEqual(self.shelf.calls[-1], 4)
        self.shelf.calls.clear()
        self.look(3)
        self.assertEqual(self.shelf.calls, [])   # whole: nothing more to ask

    def test_text_with_the_audio(self):
        self.said = ["loading 50%", '{"at": 0.75, "text": "Preface"}', "{broken", '{"at": 61.234, "text": "It  was \\u201ccold\\u201d."}']
        (self.source / "x.pdf").write_text("x")
        self.look(3)
        text = (self.library / "Ann/A B Tale/001 - Preface.lrc").read_text(encoding="utf-8")
        self.assertEqual(text, "[00:00.75] Preface\n[01:01.23] It was \u201ccold\u201d.\n")

    def test_long_chapters_are_cut(self):
        novel = (["x" * 100] * 5 + [""]) * 200
        got = make_books.split_long([{"title": "One", "sentences": ["x" * 60000]}, {"title": "Two", "sentences": novel}])
        self.assertEqual([c["title"] for c in got], ["One", "Two, part 1", "Two, part 2", "Two, part 3", "Two, part 4"])
        self.assertEqual(sum((c["sentences"] for c in got[1:]), []), novel)
        self.assertEqual(got[1]["sentences"][-1], "")   # after a paragraph
        self.assertEqual(make_books.split_long(got), got)

    def test_estimate(self):
        lines = spoken.estimate("One", ["a" * 47, "", "b" * 50], 100 / 10 + 0.75 + 1.6 + 2 + 3 * 0.4)   # ten letters a second
        self.assertEqual([(round(at, 2), s[0]) for at, s in lines], [(2.65, "a"), (8.15, "b")])
        self.assertEqual(spoken.estimate("", [], 5), [])
        chapter = {"title": "One", "sentences": ["Hi."]}
        self.assertTrue(spoken.lrc([], chapter, b"").startswith(spoken.ESTIMATED))   # no sound: still no error

    def test_marked_as_finished_in_the_middle(self):
        (self.source / "x.pdf").write_text("x")
        self.look(3)
        self.shelf.place = {"currentTime": 10000, "isFinished": True}
        self.look(3)
        self.assertEqual(self.spoken, ["Preface", "One"])

    def test_whole_book(self):
        self.maker.whole = True
        (self.source / "x.pdf").write_text("x")
        self.look(6)
        self.assertEqual(self.spoken, ["Preface", "One", "Two", "Three"])

    def test_goes_on_after_a_failure(self):
        (self.source / "Bea").mkdir()
        (self.source / "Bea" / "x.epub").write_text("x")
        self.break_at = "One"
        self.look(2)
        self.break_at = None
        self.look()
        self.assertEqual(self.spoken, ["Preface"])   # waits
        self.maker.failed.clear()
        self.look()
        self.assertEqual(self.spoken, ["Preface", "One"])
        self.assertIn("Bea/A B Tale/002 - One.mp3", self.files())

    def test_never_touches_a_book_that_is_there(self):
        (self.library / "Ann" / "A B Tale").mkdir(parents=True)
        (self.source / "x.txt").write_text("x")
        self.look(2)
        self.assertIn("Ann/A B Tale (2)/001 - Preface.mp3", self.files())

    def test_deleted_book_stays_deleted(self):
        (self.source / "x.pdf").write_text("x")
        self.look(3)
        self.shelf.place = {"currentTime": 14000, "isFinished": False}
        for f in self.files():
            (self.library / f).unlink()
        (self.library / "Ann" / "A B Tale").rmdir()
        self.look(3)
        self.assertEqual(self.files(), [])


if __name__ == "__main__":
    unittest.main()
