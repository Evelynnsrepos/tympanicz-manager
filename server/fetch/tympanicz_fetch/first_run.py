# First start of a new server: creates the login on Navidrome and Audiobookshelf and adds the two
# Audiobookshelf libraries. Run by install.sh inside the fetch container; does nothing if they are set up.
import json
import os
import sys
import time
import urllib.error
import urllib.request


def call(url, body=None, token=None, timeout=30):
    """JSON in and out. POSTs when there is a body."""
    headers = {"Content-Type": "application/json", "x-return-tokens": "true"}
    if token:
        headers["Authorization"] = headers["X-ND-Authorization"] = f"Bearer {token}"  # Navidrome's own name for it
    data = None if body is None else json.dumps(body).encode()
    with urllib.request.urlopen(urllib.request.Request(url, data, headers), timeout=timeout) as r:
        raw = r.read()
    try:
        return json.loads(raw)
    except ValueError:  # "OK"
        return {}


def wait_for(url, seconds=180):
    end = time.monotonic() + seconds
    while True:
        try:
            return call(url, timeout=5)
        except OSError:  # includes HTTP errors while it is starting
            if time.monotonic() > end:
                raise
            time.sleep(2)


def setup_navidrome(url, user, password):
    wait_for(f"{url}/ping")
    try:
        call(f"{url}/auth/createAdmin", {"username": user, "password": password})
    except urllib.error.HTTPError as e:
        if e.code != 403:  # 403: there is an admin already
            raise
        return False
    return True


def setup_audiobookshelf(url, user, password):
    new = not wait_for(f"{url}/status")["isInit"]
    if new:
        call(f"{url}/init", {"newRoot": {"username": user, "password": password}})
    try:
        token = call(f"{url}/login", {"username": user, "password": password})["user"]["accessToken"]
    except urllib.error.HTTPError as e:
        if new or e.code != 401:
            raise
        return False  # set up earlier with another login: leave it alone
    if not call(f"{url}/api/libraries", token=token)["libraries"]:
        for name, folder, kind, provider in (("Audiobooks", "/audiobooks", "book", "audible"),
                                             ("Podcasts", "/podcasts", "podcast", "itunes")):
            call(f"{url}/api/libraries", {"name": name, "folders": [{"fullPath": folder}],
                                          "mediaType": kind, "provider": provider}, token)
    return new


def main():
    env = os.environ
    user, password = env["NAVIDROME_USER"], env["NAVIDROME_PASSWORD"]
    for name, setup, url in (("Navidrome", setup_navidrome, env["NAVIDROME_URL"].rstrip("/")),
                             ("Audiobookshelf", setup_audiobookshelf, "http://audiobookshelf")):
        try:
            print(f"{name}: {'login created' if setup(url, user, password) else 'was set up already'}")
        except (OSError, KeyError) as e:
            sys.exit(f"{name}: setup failed: {e}")


if __name__ == "__main__":
    main()
