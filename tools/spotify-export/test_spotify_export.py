# Tests the Spotify export conversions (API track objects and the data-download zip) without network.
import json
import os
import tempfile
import unittest
import zipfile

import spotify_export as se


class Export(unittest.TestCase):
    def test_api_track(self):
        t = se.track_from_api({"type": "track", "name": "Joga", "artists": [{"name": "Björk"}],
                               "album": {"name": "Homogenic"}, "duration_ms": 305000,
                               "external_ids": {"isrc": "GBAAA9700001"}})
        self.assertEqual(t, {"title": "Joga", "artists": ["Björk"], "album": "Homogenic", "durationMs": 305000,
                             "isrc": "GBAAA9700001"})
        self.assertIsNone(se.track_from_api({"type": "episode", "name": "Pod"}))
        self.assertIsNone(se.track_from_api(None))

    def test_zip(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "data.zip")
            with zipfile.ZipFile(path, "w") as z:
                z.writestr("Spotify Account Data/Playlist1.json", json.dumps({"playlists": [
                    {"name": "Gym", "items": [{"track": {"trackName": "Uprising", "artistName": "Muse",
                                                         "albumName": "The Resistance"}}, {"episode": {}}]}]}))
                z.writestr("Spotify Account Data/YourLibrary.json", json.dumps({"tracks": [
                    {"artist": "Björk", "album": "Homogenic", "track": "Joga"}]}))
            out = se.export_zip(path)
        self.assertEqual([p["name"] for p in out], ["Liked Songs", "Gym"])
        self.assertEqual(out[1]["tracks"][0]["artists"], ["Muse"])
        self.assertEqual(len(out[1]["tracks"]), 1)


if __name__ == "__main__":
    unittest.main()
