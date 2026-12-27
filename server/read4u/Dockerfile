# Image for Read4U on the server: its voices on the processor, ffmpeg, and the script that watches the folder.
FROM python:3.12-slim
RUN apt-get update && apt-get install -y --no-install-recommends ffmpeg libportaudio2 && rm -rf /var/lib/apt/lists/*
# PyTorch without graphics card support: several GB smaller. Below 2.16, as Read4U asks.
ARG TORCH_INDEX=https://download.pytorch.org/whl/cpu
RUN pip install --no-cache-dir "torch<2.16" --index-url "$TORCH_INDEX"
ARG READ4U_COMMIT=stable
RUN pip install --no-cache-dir "read4u[pocket] @ https://github.com/Evelynnsrepos/Reed4U/archive/$READ4U_COMMIT.tar.gz"
COPY make_books.py shelf.py /app/
ENV HOME=/data PYTHONUNBUFFERED=1
CMD ["python", "/app/make_books.py"]
