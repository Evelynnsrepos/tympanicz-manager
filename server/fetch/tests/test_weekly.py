# Tests of the ListenBrainz part without a network: links, picking the newest weekly playlist, reading its songs.
import unittest

from tympanicz_fetch import weekly

ID = "7f4cf4d3-f5ca-453a-b5c8-00e8a30a9ba"


def playlist(n, patch, date, title="x"):
    return {"playlist": {"identifier": f"https://listenbrainz.org/playlist/{ID}{n}", "title": title, "date": date,
                         "extension": {"https://musicbrainz.org/doc/jspf#playlist": {
                             "additional_metadata": {"algorithm_metadata": {"source_patch": patch}}}}, "track": []}}


class Weekly(unittest.TestCase):
    def test_links(self):
        self.assertEqual(weekly.user_of("https://listenbrainz.org/user/eve%20b/"), "eve b")
        for other in ("https://listenbrainz.org.evil.example/user/eve", "https://youtube.com/@eve", "", None):
            self.assertIsNone(weekly.user_of(other))

    def test_newest(self):
        asked = []

        def get(path):
            asked.append(path)
            if path.startswith("/user/"):
                return {"playlists": [playlist(1, "weekly-exploration", "2026-12-14"),
                                      playlist(2, "weekly-exploration", "2026-12-21", "This week"),
                                      playlist(3, "weekly-jams", "2026-12-22")]}
            return {"playlist": {"track": [{"creator": "Muse", "title": "Uprising", "duration": 305000}, {"creator": "?"}]}}

        title, songs = weekly.newest("a/b", get)
        self.assertEqual(title, "This week")
        self.assertEqual(songs, [{"source": weekly.SOURCE, "artist": "Muse", "title": "Uprising", "durationMs": 305000}])
        self.assertEqual(asked, ["/user/a%2Fb/playlists/createdfor?count=25", f"/playlist/{ID}2"])
        self.assertIsNone(weekly.newest("eve", lambda path: {"playlists": []}))


if __name__ == "__main__":
    unittest.main()
