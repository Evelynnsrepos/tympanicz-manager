# Entry point: reads settings from environment variables, starts the worker and the HTTP API.
# Run with `python -m tympanicz_fetch`; see server/README.md for the variables.
import logging
import os
import sys

from .accounts import Accounts
from .api import make_server
from .store import Store
from .subsonic import Subsonic
from .worker import Worker
from .ytdlp_runner import Runner


def main():
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(name)s %(levelname)s %(message)s")
    env = os.environ.get
    token = env("FETCH_TOKEN", "")
    if len(token) < 16:
        sys.exit("FETCH_TOKEN must be set to a random string of at least 16 characters")
    music_dir, data_dir = env("MUSIC_DIR", "/music"), env("DATA_DIR", "/data")
    os.makedirs(data_dir, exist_ok=True)
    store = Store(os.path.join(data_dir, "fetch.sqlite"))
    subsonic = None
    if env("NAVIDROME_URL"):
        subsonic = Subsonic(env("NAVIDROME_URL"), env("NAVIDROME_USER", ""), env("NAVIDROME_PASSWORD", ""))
        try:
            subsonic.ping()
        except Exception as e:  # Navidrome may still be starting; playlist sync retries per job
            logging.warning("Navidrome not reachable yet: %s", e)
    worker = Worker(store, Runner(music_dir, env("YTDLP_COOKIES")), subsonic)
    worker.start()
    port = int(env("FETCH_PORT", "8765"))
    logging.info("tympanicz-fetch on port %s, music in %s", port, music_dir)
    accounts = None
    if len(env("ACCOUNTS_TOKEN", "")) >= 16:
        accounts = env("ACCOUNTS_TOKEN"), Accounts(
            env("ABS_URL", ""), env("NAVIDROME_URL", ""), env("NAVIDROME_USER", ""), env("NAVIDROME_PASSWORD", ""), token).logins
    make_server("0.0.0.0", port, token, store, worker, music_dir, accounts).serve_forever()


if __name__ == "__main__":
    main()
