# Picks the best YouTube search result for a wanted song (artist, title, optional duration).
# Scores title/artist similarity, duration distance and upload type; low scores go to the review list.
import re
from difflib import SequenceMatcher

from .titles import clean_channel, clean_title

ACCEPT_SCORE = 0.72  # at or above: download without asking
# Whole words: "Alive" and "Discovery" are not live versions or covers.
_VARIANTS = re.compile(r"\b(live|cover|remix|karaoke|instrumental|sped up|slowed|nightcore|8d)\b", re.I)


def _norm(text):
    text = clean_title(text).lower()
    text = re.sub(r"\(.*?\)|\[.*?\]", " ", text)  # feat./remaster notes
    return re.sub(r"[^\w]+", " ", text).strip()


def _sim(a, b):
    a, b = _norm(a), _norm(b)
    if not a or not b:
        return 0.0
    if a in b or b in a:
        return 1.0 if a == b else 0.9
    return SequenceMatcher(None, a, b).ratio()


def score(want, cand):
    """want: {artist, title, durationMs?}; cand: flat yt-dlp search entry. Returns 0..1."""
    title = cand.get("title") or ""
    channel = clean_channel(cand.get("channel") or cand.get("uploader") or "")
    s_title = _sim(want["title"], title)
    s_artist = 1.0
    if want.get("artist"):
        first = want["artist"].split(",")[0]
        s_artist = max(_sim(first, channel), 1.0 if _norm(first) in _norm(title) else 0.0)
    total = 0.55 * s_title + 0.30 * s_artist
    want_ms, dur = want.get("durationMs"), cand.get("duration")
    if want_ms and dur:
        diff = abs(dur - want_ms / 1000)
        total += 0.15 if diff <= 3 else 0.10 if diff <= 8 else 0.0 if diff <= 20 else -0.3
    else:
        total += 0.08
    if (cand.get("channel") or "").endswith("- Topic"):
        total += 0.05  # YouTube Music auto-generated "song" upload: clean audio, right tags
    wanted = want["title"] + " " + (want.get("artist") or "")
    if {v.lower() for v in _VARIANTS.findall(title)} - {v.lower() for v in _VARIANTS.findall(wanted)}:
        total -= 0.35
    return max(0.0, min(1.0, total))


def best(want, candidates):
    """Returns (best_candidate_or_None, score, ranked list of (score, candidate))."""
    ranked = sorted(((score(want, c), c) for c in candidates), key=lambda p: -p[0])
    if not ranked:
        return None, 0.0, []
    return ranked[0][1], ranked[0][0], ranked
