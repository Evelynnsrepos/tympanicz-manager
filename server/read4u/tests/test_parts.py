# Tests for going on in the middle of a paused chapter (parts.py), with audio of a known length for each sentence.
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent.parent))
from parts import HEAD, Part, reached  # noqa: E402

RATE = 1000
CHAPTER = {"title": "One", "sentences": ["He left.", "", "Dr. Who", "stayed, for now.", "No. No.", "That is the end."]}


def speak(texts, seconds=1):
    """(wav, stderr) like r4u: one second for each, every second with its own number."""
    head = bytearray(HEAD)
    struct.pack_into("<I", head, 24, RATE)
    rows = ["loading a model"] + [json.dumps({"at": i * seconds, "text": t}) for i, t in enumerate(texts)]
    return bytes(head) + b"".join(struct.pack("<h", i + 1) * RATE * seconds for i in range(len(texts))), rows


class Parts(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)

    def part(self, voice="fast"):
        return Part(self.folder, 3, voice, CHAPTER)

    def test_where_it_is(self):
        said = [(0, "One"), (1, "He left."), (2, "Doctor Who stayed, for now."), (3, "No."), (4, "No."), (5, "That is the end.")]
        self.assertEqual(reached(CHAPTER["sentences"], said, 9), (5, 5))
        self.assertEqual(reached(CHAPTER["sentences"], said, 4.5), (0, 0))   # "No." could be anywhere after words that weren't found
        self.assertEqual(reached(CHAPTER["sentences"], said, 2.5), (0, 0))   # said in other words: not a place to go on
        plainly = [(0, "He left."), (1, "Dr. Who stayed, for now."), (2, "No."), (3, "No.")]
        self.assertEqual(reached(CHAPTER["sentences"], plainly, 9), (4, 2))   # the second "No." is inside a sentence
        self.assertEqual(reached(CHAPTER["sentences"], [], 9), (0, 0))       # a Read4U without --timing

    def test_pause_twice_and_finish(self):
        wav, said = speak(["One", "He left.", "Dr. Who stayed, for now."])
        self.part().keep(wav[:-RATE], said)
        part = self.part()
        self.assertEqual((part.next, part.seconds()), (2, 2))
        part.keep(*speak(["Dr. Who stayed, for now.", "No."]))
        part = self.part()
        self.assertEqual((part.next, part.seconds()), (4, 3))
        part.keep(*speak(["No."]))   # nothing new: the old one stays
        part = self.part()
        self.assertEqual(part.next, 4)
        wav, lines = part.whole(*speak(["No. No.", "That is the end."]))
        self.assertEqual([at for at, _ in lines], [0, 1, 2, 3, 4])
        self.assertEqual((len(wav) - HEAD) / 2 / RATE, 5 + 2)
        part.drop()
        self.assertEqual(list(self.folder.iterdir()), [])

    def test_another_voice_starts_over(self):
        self.part().keep(*speak(["One", "He left.", "Dr. Who stayed, for now."]))
        self.assertEqual(self.part("slow").next, 0)


if __name__ == "__main__":
    unittest.main()
