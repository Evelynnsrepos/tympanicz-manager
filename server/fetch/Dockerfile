# Image for tympanicz-fetch: Python + ffmpeg + Deno (yt-dlp needs a JS runtime for YouTube).
FROM python:3.13-slim
RUN apt-get update && apt-get install -y --no-install-recommends ffmpeg && rm -rf /var/lib/apt/lists/*
COPY --from=denoland/deno:bin /deno /usr/local/bin/deno
WORKDIR /app
COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt
COPY tympanicz_fetch ./tympanicz_fetch
ENV HOME=/data PIP_DISABLE_PIP_VERSION_CHECK=1 PYTHONUNBUFFERED=1
# YouTube changes often: update yt-dlp on every start, keep going offline.
CMD pip install --no-cache-dir --user -q -U "yt-dlp[default]" || true; exec python -m tympanicz_fetch
