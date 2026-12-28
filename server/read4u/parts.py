# A chapter that was paused while Read4U spoke it: the audio up to the last whole sentence, kept in hidden files in
# the book's folder until it goes on. Needs `r4u synth --timing`. The same as src/ebook/ChapterPart.cpp in the app.
import json
import re
import struct

import spoken

HEAD = 44   # bytes of the WAV header that r4u writes


def plain(text):
    """What survives Read4U's cleaning up of marks and spaces."""
    return re.sub(r"[\W_]", "", text).lower()


def reached(sentences, lines, seconds):
    """Read4U joins and splits sentences its own way. The last of `lines` that starts together with one of
    `sentences` and has everything before it in the first `seconds` of audio: (index in sentences, in lines)."""
    text, starts = "", {}
    for i, s in enumerate(sentences):
        if plain(s):
            starts[len(text)] = i
        text += plain(s)
    best, at = (0, 0), 0
    for i, (start, said) in enumerate(lines):
        if start > seconds:
            break
        p = plain(said)
        found = text.find(p, at) if p else -1
        # Not there: the title, or words that were written out ("Dr."). After such a gap a short one ("No.") says nothing.
        if found < 0 or found - at > 2000 or (found > at and len(p) < 12):
            continue
        if starts.get(found, 0) > 0:
            best = (starts[found], i)
        at = found + len(p)
    return best


class Part:
    """next: the sentence to go on with; lines: [(seconds, sentence)] of `pcm`, which is 16-bit mono."""

    def __init__(self, folder, n, voice, chapter):
        self.about, self.sound = folder / f".part-{n}.json", folder / f".part-{n}.pcm"
        self.text = [voice, chapter["title"], *chapter["sentences"]]
        self.sentences, self.title = chapter["sentences"], chapter["title"]
        self.next, self.rate, self.lines, self.pcm = 0, 0, [], b""
        try:
            kept = json.loads(self.about.read_text())
            pcm = self.sound.read_bytes()
            if kept["text"] == self.text and len(pcm) == kept["bytes"]:
                self.next, self.rate, self.lines, self.pcm = kept["next"], kept["rate"], kept["lines"], pcm
        except (OSError, ValueError, KeyError):
            pass   # there is none

    def seconds(self):
        return len(self.pcm) / 2 / self.rate if self.rate else 0

    def keep(self, wav, said):
        """What was spoken since, up to the start of the sentence that was on its way."""
        if len(wav) < HEAD:
            return
        rate, lines = struct.unpack_from("<I", wav, 24)[0], spoken.timed(said)
        sentence, line = reached(self.sentences[self.next:], lines, (len(wav) - HEAD) / 2 / rate)
        if not sentence or (self.next and rate != self.rate):
            return
        self.lines = self.lines + [(at + self.seconds(), text) for at, text in lines[:line]]
        self.pcm += wav[HEAD:HEAD + round(lines[line][0] * rate) * 2]
        self.next, self.rate = self.next + sentence, rate
        self.sound.write_bytes(self.pcm)
        self.about.write_text(json.dumps({"text": self.text, "next": self.next, "rate": rate, "lines": self.lines, "bytes": len(self.pcm)}))

    def whole(self, wav, said):
        """(audio, lines) of the chapter now that the rest is spoken; None if Read4U uses another voice since."""
        lines = spoken.timed(said)
        if not self.next:
            return wav, lines
        rate = struct.unpack_from("<I", wav, 24)[0]
        if rate != self.rate:
            return None
        lines = lines and [tuple(x) for x in self.lines] + [(at + self.seconds(), text) for at, text in lines]
        tail = bytes(2 * int(spoken.TAIL * rate)) if self.title else b""   # Read4U's pause at the end of a chapter
        return wav[:HEAD] + self.pcm + wav[HEAD:] + tail, lines

    def drop(self):
        self.about.unlink(missing_ok=True)
        self.sound.unlink(missing_ok=True)
