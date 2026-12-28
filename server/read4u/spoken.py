# The text of a chapter with the time each sentence is read, as an .lrc file next to its audio, for the app's
# read-along view (docs/READ-ALONG.md). The same as src/lyrics/SpokenText.cpp in the app.
import json
import struct

ESTIMATED = "[re:estimated]"
LEAD, AFTER_TITLE, TAIL, PAUSE = 0.75, 1.6, 2, 0.4   # seconds, how Read4U reads a chapter


def timed(said):
    """[(seconds, sentence)] from what `r4u synth --timing` said; empty from one that doesn't know --timing."""
    out = []
    for row in said:
        if row.startswith('{"at"'):
            try:
                line = json.loads(row)
                out.append((line["at"], line["text"]))
            except (ValueError, KeyError):
                pass
    return out


def estimate(title, sentences, seconds):
    """The same by the length of the sentences."""
    chars, lead, after, pause = len(title) + sum(map(len, sentences)), LEAD, AFTER_TITLE, PAUSE
    talking = seconds - lead - after - TAIL - pause * len(sentences)
    if talking < seconds / 3:   # the pauses can't be like that
        talking, lead, after, pause = seconds, 0, 0, 0
    per_char = talking / max(1, chars)
    at, out = lead + len(title) * per_char + after, []
    for s in sentences:
        if s.strip():
            out.append((at, s))
        at += len(s) * per_char + pause
    return out


def lrc(said, chapter, wav):
    lines = timed(said)
    head = "" if lines else ESTIMATED + "\n"
    if not lines:
        rate = struct.unpack_from("<I", wav, 24)[0] if len(wav) > 44 else 0
        lines = estimate(chapter["title"], chapter["sentences"], (len(wav) - 44) / 2 / rate if rate else 0)
    stamp = lambda at: "[{:02d}:{:02d}.{:02d}]".format(*(lambda h: (h // 6000, h // 100 % 60, h % 100))(round(at * 100)))
    return head + "".join(f"{stamp(at)} {' '.join(text.split())}\n" for at, text in lines)
