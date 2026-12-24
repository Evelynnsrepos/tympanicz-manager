# Unit tests for title cleanup, search matching and playlist-list / Spotify import parsing (no network).
import unittest

from tympanicz_fetch import matcher
from tympanicz_fetch.importers import parse_lines, parse_spotify
from tympanicz_fetch.titles import clean_title, tags_from_info


class Titles(unittest.TestCase):
    def test_strip_noise(self):
        self.assertEqual(clean_title("Daft Punk - One More Time (Official Video)"), "Daft Punk - One More Time")
        self.assertEqual(clean_title("Song [Lyrics]  [HD]"), "Song")

    def test_music_upload_tags_win(self):
        t = tags_from_info({"id": "x", "title": "Whatever", "artist": "Björk", "track": "Joga", "album": "Homogenic"})
        self.assertEqual(t, {"artist": "Björk", "title": "Joga", "album": "Homogenic"})

    def test_parse_video_title(self):
        t = tags_from_info({"id": "x", "title": "Muse - Uprising [Official Music Video]", "channel": "MuseVEVO"})
        self.assertEqual((t["artist"], t["title"], t["album"]), ("Muse", "Uprising", "Singles"))

    def test_channel_fallback(self):
        t = tags_from_info({"id": "x", "title": "Pjanoo", "channel": "Eric Prydz - Topic"})
        self.assertEqual((t["artist"], t["title"]), ("Eric Prydz", "Pjanoo"))


class Matching(unittest.TestCase):
    want = {"artist": "Daft Punk", "title": "One More Time", "durationMs": 320000}

    def test_prefers_right_song(self):
        cands = [
            {"title": "One More Time (Live)", "channel": "Daft Punk", "duration": 330},
            {"title": "One More Time", "channel": "Daft Punk - Topic", "duration": 321},
            {"title": "Something Else", "channel": "Other", "duration": 200},
        ]
        best, score, _ = matcher.best(self.want, cands)
        self.assertEqual(best["channel"], "Daft Punk - Topic")
        self.assertGreaterEqual(score, matcher.ACCEPT_SCORE)

    def test_bad_match_goes_to_review(self):
        _, score, _ = matcher.best(self.want, [{"title": "Cooking tutorial", "channel": "Chef", "duration": 900}])
        self.assertLess(score, matcher.ACCEPT_SCORE)

    def test_empty(self):
        self.assertEqual(matcher.best(self.want, [])[0], None)

    def test_variants_are_whole_words(self):
        for title, other in [("Stayin' Alive", "Stayin' Alive (Live)"), ("Discovery", "Discovery (Cover)")]:
            want = {"artist": "Ann", "title": title, "durationMs": None}
            plain = matcher.score({**want, "title": title[:-1]}, {"title": title, "channel": "Ann"})
            self.assertGreaterEqual(plain, matcher.ACCEPT_SCORE)
            self.assertLess(matcher.score(want, {"title": other, "channel": "Ann"}), matcher.ACCEPT_SCORE)


class Importers(unittest.TestCase):
    def test_lines(self):
        text = """# my list
https://youtu.be/abc
#playlist: Gym
Muse - Uprising
Daft Punk,Around the World
Justice,D.A.N.C.E.,Party
"""
        e = parse_lines(text)
        self.assertEqual(e[0]["source"], "https://youtu.be/abc")
        self.assertIsNone(e[0]["playlist"])
        self.assertEqual((e[1]["artist"], e[1]["title"], e[1]["playlist"]), ("Muse", "Uprising", "Gym"))
        self.assertEqual((e[2]["artist"], e[2]["title"]), ("Daft Punk", "Around the World"))
        self.assertEqual(e[3]["playlist"], "Party")
        self.assertEqual(len(e), 4)

    def test_spotify(self):
        doc = {"format": "tympanicz-import/1", "playlists": [
            {"name": "Liked Songs", "tracks": [{"title": "Joga", "artists": ["Björk"], "durationMs": 305000},
                                               {"title": ""}]}]}
        e = parse_spotify(doc)
        self.assertEqual(e, [{"source": "", "artist": "Björk", "title": "Joga", "durationMs": 305000,
                              "playlist": "Liked Songs"}])
        with self.assertRaises(ValueError):
            parse_spotify({"format": "other"})


if __name__ == "__main__":
    unittest.main()
