# Container image for tympanicz-sync. Build from the repo root:
#   docker build -t tympanicz-sync server
FROM debian:trixie-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
        cmake g++ make qt6-base-dev qt6-httpserver-dev qt6-websockets-dev libqt6sql6-sqlite \
    && rm -rf /var/lib/apt/lists/*
COPY . /src
RUN cmake -S /src -B /build -DCMAKE_BUILD_TYPE=Release && cmake --build /build -j && cmake --install /build --prefix /out

FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
        libqt6core6t64 libqt6network6 libqt6sql6 libqt6sql6-sqlite libqt6httpserver6 \
    && rm -rf /var/lib/apt/lists/* && useradd -r -u 10001 tympanicz && mkdir /data && chown tympanicz /data
COPY --from=build /out/bin/tympanicz-sync /usr/local/bin/
USER tympanicz
VOLUME /data
EXPOSE 8787
ENV TYMPANICZ_SYNC_DATA=/data
ENTRYPOINT ["tympanicz-sync", "--listen", "0.0.0.0"]
