#!/bin/sh
# Gets the newest version of the parts that talk to YouTube, because YouTube changes often. The `updater`
# container runs it every night, so it needs no timer from the system. By hand: docker compose exec updater sh update-youtube.sh
set -e
docker compose pull -q invidious companion
docker compose up -d invidious companion
docker compose restart invidious companion fetch   # fetch gets the newest yt-dlp when it starts
docker image prune -f
