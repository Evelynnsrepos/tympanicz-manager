# Tests for the audiobook folder watcher, with Read4U and ffmpeg replaced by a small fake.
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).parent.parent))
import make_books  # noqa: E402


class MakeBooks(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.source, self.shelf = Path(tmp.name) / "pdfs", Path(tmp.name) / "books"
        self.done = Path(tmp.name) / "made.json"
        self.source.mkdir()
        self.shelf.mkdir()
        self.spoken, self.break_at, self.failed = [], None, {}
        self.book = {"title": "A/B: Tale", "lang": "en", "author": "Ann", "cover": "aGk=", "chapters": [
            {"title": "One", "sentences": ["Hi."]}, {"title": "Empty", "sentences": [""]},
            {"title": "Two", "sentences": ["Yo."]}]}
        patch = mock.patch.object(make_books, "run", self.run_fake)
        patch.start()
        self.addCleanup(patch.stop)

    def run_fake(self, args, input=None):
        if args[1] == "extract":
            return json.dumps(self.book).encode()
        if args[0] == "ffmpeg":
            Path(args[-1]).write_bytes(input)
            return b""
        if args[-1] == self.break_at:
            raise RuntimeError("no voice")
        self.spoken.append(args[-1])
        return input

    def look(self, before):
        return make_books.look(self.source, self.shelf, self.done, before, self.failed)

    def files(self):
        return sorted(str(p.relative_to(self.shelf)) for p in self.shelf.rglob("*") if p.is_file())

    def test_makes_each_book_once(self):
        (self.source / "x.pdf").write_text("x")
        before = self.look([])
        self.assertEqual(self.files(), [])   # may still be copying
        self.look(self.look(before))
        self.assertEqual(self.files(), [f"Ann/A B Tale/{f}" for f in ("001 - One.mp3", "002 - Two.mp3", "cover.jpg")])
        self.assertEqual(self.spoken, ["One", "Two"])

    def test_goes_on_after_a_failure(self):
        (self.source / "Bea").mkdir()
        (self.source / "Bea" / "x.epub").write_text("x")
        self.break_at = "Two"
        before = self.look(self.look([]))
        self.break_at = None
        self.look(before)
        self.assertFalse(self.done.exists())   # waits an hour
        self.failed.clear()
        self.look(before)
        self.assertEqual(self.spoken, ["One", "Two"])
        self.assertIn("Bea/A B Tale/002 - Two.mp3", self.files())

    def test_never_touches_a_book_that_is_there(self):
        (self.shelf / "Ann" / "A B Tale").mkdir(parents=True)
        (self.source / "x.txt").write_text("x")
        self.look(self.look([]))
        self.assertIn("Ann/A B Tale (2)/001 - One.mp3", self.files())


if __name__ == "__main__":
    unittest.main()
