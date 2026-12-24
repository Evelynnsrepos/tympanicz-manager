#!/usr/bin/env bash
# Sets up a whole Tympanicz server: Audiobookshelf, Navidrome, the music downloader, Invidious and
# the sync server, all in Docker. Made for a fresh Debian 13. Run it again to update everything:
#   sudo bash install.sh
set -euo pipefail

REPO=${TYMPANICZ_REPO:-https://github.com/Evelynnsrepos/tympanicz-manager}
BRANCH=${TYMPANICZ_BRANCH:-main}
CODE=${TYMPANICZ_CODE:-/opt/tympanicz-manager}
FOLDER=${TYMPANICZ_FOLDER:-/srv/tympanicz}   # books, podcasts, music and all databases

say() { printf '\n\033[1m%s\033[0m\n' "$*"; }
die() { echo "Error: $*" >&2; exit 1; }

get_code() {
    if ! command -v git >/dev/null || ! command -v curl >/dev/null || ! command -v openssl >/dev/null; then
        command -v apt-get >/dev/null || die "install git, curl and openssl first"
        apt-get update -q && apt-get install -yq git curl openssl ca-certificates
    fi
    if ! docker compose version >/dev/null 2>&1; then
        [ -e /etc/NIXOS ] && die "on NixOS set virtualisation.docker.enable = true; and rebuild first"
        say "Installing Docker"
        local script
        script=$(mktemp)
        curl -fsSL https://get.docker.com -o "$script"
        sh "$script"
        rm -f "$script"
    fi
    say "Getting Tympanicz"
    if [ -d "$CODE/.git" ]; then
        git -C "$CODE" pull --ff-only -q
    else
        git clone -q --depth 1 --branch "$BRANCH" "$REPO" "$CODE"
    fi
}

is_private() { [[ $1 =~ ^(10\.|192\.168\.|172\.(1[6-9]|2[0-9]|3[01])\.) ]]; }
my_address() { ip -4 route get 1.1.1.1 | sed -n 's/.* src \([0-9.]*\).*/\1/p'; }

write_env() {
    local user=${TYMPANICZ_USER:-} password=${TYMPANICZ_PASSWORD:-} bind=127.0.0.1
    if [ -t 0 ]; then
        say "Pick the login for your server (Audiobookshelf and Navidrome)"
        [ -n "$user" ] || read -rp "Username: " user
        [ -n "$password" ] || { read -rsp "Password (10+ characters, empty = make one up): " password; echo; }
    fi
    user=${user:-tympanicz}
    if [ -z "$password" ]; then
        password=$(openssl rand -hex 10)
        echo "Password: $password   <- write this down"
    fi
    [ ${#password} -ge 10 ] || die "the password needs 10 or more characters"
    [[ $user$password != *\'* ]] || die "please leave out the ' character"
    # A public address means a rented server: nothing may be open to the internet without https.
    is_private "$(my_address)" && bind=0.0.0.0
    (umask 077; cat > .env.new <<EOF
# Written by install.sh. What each line means: .env.example
BIND_ADDRESS=$bind
MEDIA_FOLDER='$FOLDER'
MUSIC_FOLDER='$FOLDER/music'
DATA_FOLDER='$FOLDER/data'
FETCH_TOKEN=$(openssl rand -hex 24)
NAVIDROME_USER='$user'
NAVIDROME_PASSWORD='$password'
INVIDIOUS_COMPANION_KEY=$(openssl rand -hex 8)
INVIDIOUS_HMAC_KEY=$(openssl rand -hex 8)
PUID=${SUDO_UID:-1000}
PGID=${SUDO_GID:-1000}
EOF
    )
    mv .env.new .env
}

setting() { sed -n "s/^$1='\{0,1\}\([^']*\)'\{0,1\}\$/\1/p" .env; }

make_folders() {
    install -d "$(setting DATA_FOLDER)"
    install -d -o "$(setting PUID)" -g "$(setting PGID)" \
        "$(setting MEDIA_FOLDER)"/{audiobooks,podcasts} "$(setting MUSIC_FOLDER)" \
        "$(setting DATA_FOLDER)"/{audiobookshelf,audiobookshelf/config,audiobookshelf/metadata,navidrome,fetch-data,sync}
}

# YouTube changes often, so the parts that talk to it get their updates every night.
nightly_updates() {
    command -v systemctl >/dev/null || return 0
    cat > /etc/systemd/system/tympanicz-youtube.service <<EOF
[Unit]
Description=Update the YouTube parts of the Tympanicz server
After=docker.service network-online.target

[Service]
Type=oneshot
WorkingDirectory=$CODE/server
ExecStart=docker compose pull -q invidious companion
ExecStart=docker compose up -d invidious companion
ExecStart=docker compose restart invidious companion fetch
ExecStart=docker image prune -f
EOF
    cat > /etc/systemd/system/tympanicz-youtube.timer <<EOF
[Unit]
Description=Nightly update of the YouTube parts of the Tympanicz server

[Timer]
OnCalendar=04:30
Persistent=true

[Install]
WantedBy=timers.target
EOF
    systemctl daemon-reload
    systemctl enable --now tympanicz-youtube.timer
}

summary() {
    local host
    host=$(my_address)
    say "Done. In Tympanicz, enter:"
    cat <<EOF
  Audiobookshelf   http://$host:13378   (your login)
  Navidrome        http://$host:4533    (your login)
  Get music        http://$host:8765    token: $(setting FETCH_TOKEN)
  YouTube          http://$host:3000
  Sync server      http://$host:8787    $1

Your files go in $(setting MEDIA_FOLDER)/audiobooks, $(setting MEDIA_FOLDER)/podcasts and $(setting MUSIC_FOLDER).
EOF
    if [ "$(setting BIND_ADDRESS)" = 127.0.0.1 ]; then
        echo
        echo "This server has a public address, so these only answer on the server itself for now."
        echo "To reach them from your devices, set up Tailscale: see 'Away from home' in server/README.md."
    fi
}

main() {
    [ "$(id -u)" = 0 ] || die "run it with sudo"
    if [ -z "${TYMPANICZ_CODE_READY:-}" ]; then
        get_code
        # Go on with the version that was just downloaded.
        TYMPANICZ_CODE_READY=1 exec bash "$CODE/server/install.sh"
    fi
    cd "$CODE/server"
    local invite="new invite code: cd $CODE/server && sudo docker compose exec sync tympanicz-sync --create-invite" new=
    [ -f .env ] || { new=1; write_env; }
    make_folders
    say "Downloading and starting everything (10 minutes or so the first time)"
    docker compose pull -q --ignore-buildable
    docker compose up -d --build --remove-orphans
    docker compose exec -T fetch python -m tympanicz_fetch.first_run
    nightly_updates
    [ -z "$new" ] || invite="invite code: $(docker compose exec -T sync tympanicz-sync --create-invite)"
    summary "$invite"
}

main "$@"
