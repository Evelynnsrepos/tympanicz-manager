#!/usr/bin/env bash
# Sets up a whole Tympanicz server: Audiobookshelf, Navidrome, the music downloader, Read4U, Invidious
# and the sync server, all in Docker. Made for a fresh Debian 13. It reads the folders, address and login
# from tympanicz.conf next to it. Run it again to update everything:  sudo bash install.sh
set -euo pipefail

REPO=${TYMPANICZ_REPO:-https://github.com/Evelynnsrepos/tympanicz-manager}
BRANCH=${TYMPANICZ_BRANCH:-main}
CODE=${TYMPANICZ_CODE:-/opt/tympanicz-manager}
FOLDER=${TYMPANICZ_FOLDER:-/srv/tympanicz}   # for the folders that tympanicz.conf doesn't name
READ4U=https://github.com/Evelynnsrepos/Reed4U
CONF=${TYMPANICZ_CONF:-}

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

# tympanicz.conf in the folder the script was started from. The one in our own copy of the code is only the
# example, so running the script there keeps the settings from last time.
find_conf() {
    local here
    here=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" && pwd)
    if [ "$here" != "$CODE/server" ] && [ -f "$here/tympanicz.conf" ]; then
        CONF=$here/tympanicz.conf
        chmod 600 "$CONF"   # your password is in it
    fi
}

# A line of tympanicz.conf. It is read, never run, so a password may contain anything but '.
conf() {
    [ -n "$CONF" ] || return 0
    sed -n "s/^[[:space:]]*$1[[:space:]]*=[[:space:]]*//p" "$CONF" | tail -n 1 |
        sed -E "s/[[:space:]]+\$//; s/^'(.*)'\$/\1/; s/^\"(.*)\"\$/\1/"
}

setting() { sed -n "s/^$1='\{0,1\}\([^']*\)'\{0,1\}\$/\1/p" .env; }

put() {
    [[ $2 != *\'* ]] || die "$1: please leave out the ' character"
    (umask 077; { grep -v "^$1=" .env || true; printf "%s='%s'\n" "$1" "$2"; } > .env.new)
    mv .env.new .env
}

put_new() { [ -n "$(setting "$1")" ] || put "$1" "$2"; }

folder_settings() {
    local base key value old
    base=$(setting MEDIA_FOLDER)   # written by older versions of this script
    base=${base:-$FOLDER}
    for key in MUSIC_FOLDER BOOKS_FOLDER PODCASTS_FOLDER PDF_FOLDER DATA_FOLDER; do
        value=$(conf "$key")
        [[ -z $value || $value = /* ]] || die "$key in tympanicz.conf needs a full path that starts with /"
        old=$(setting "$key")
        if [ "$key" = DATA_FOLDER ] && [ -n "$value" ] && [ -d "$old" ] && [ "$value" != "$old" ] && [ ! -d "$value" ]; then
            die "DATA_FOLDER changed. Your databases are still in $old: stop the services, move that folder to $value, then run this again"
        fi
        [ -z "$value" ] || put "$key" "$value"
    done
    put_new MUSIC_FOLDER "$base/music"
    put_new BOOKS_FOLDER "$base/audiobooks"
    put_new PODCASTS_FOLDER "$base/podcasts"
    put_new PDF_FOLDER "$base/pdfs"
    put_new DATA_FOLDER "$base/data"
}

login_settings() {
    local user password
    user=$(conf USERNAME)
    user=${user:-${TYMPANICZ_USER:-$(setting NAVIDROME_USER)}}
    password=$(conf PASSWORD)
    password=${password:-${TYMPANICZ_PASSWORD:-$(setting NAVIDROME_PASSWORD)}}
    if [ -t 0 ] && { [ -z "$user" ] || [ -z "$password" ]; }; then
        say "Pick the login for your server (Audiobookshelf and Navidrome)"
        [ -n "$user" ] || read -rp "Username: " user
        [ -n "$password" ] || { read -rsp "Password (10+ characters, empty = make one up): " password; echo; }
    fi
    if [ -z "$password" ]; then
        password=$(openssl rand -hex 10)
        echo "Password: $password   <- write this down"
    fi
    [ ${#password} -ge 10 ] || die "the password needs 10 or more characters"
    put NAVIDROME_USER "${user:-tympanicz}"
    put NAVIDROME_PASSWORD "$password"
}

write_env() {
    local bind=127.0.0.1 newest
    [ -f .env ] || (umask 077; echo "# Written by install.sh. What each line means: .env.example" > .env)
    folder_settings
    login_settings
    # A public address means a rented server: nothing may be open to the internet without https.
    is_private "$(my_address)" && bind=0.0.0.0
    put_new BIND_ADDRESS "$bind"
    put_new FETCH_TOKEN "$(openssl rand -hex 24)"
    put_new INVIDIOUS_COMPANION_KEY "$(openssl rand -hex 8)"
    put_new INVIDIOUS_HMAC_KEY "$(openssl rand -hex 8)"
    put_new PUID "${SUDO_UID:-1000}"
    put_new PGID "${SUDO_GID:-1000}"
    [ -z "$(conf READ4U_WHOLE_BOOK)" ] || put READ4U_WHOLE_BOOK "$(conf READ4U_WHOLE_BOOK)"
    # The exact version, so Docker builds Read4U again only when there is a new one.
    newest=$(git ls-remote "$READ4U" refs/heads/stable | cut -f 1)
    [ -z "$newest" ] || put READ4U_COMMIT "$newest"
}

make_folders() {
    local key folder uid gid
    uid=$(setting PUID) gid=$(setting PGID)
    for key in BOOKS_FOLDER PODCASTS_FOLDER MUSIC_FOLDER PDF_FOLDER; do
        folder=$(setting "$key")
        [ -d "$folder" ] || install -d -o "$uid" -g "$gid" "$folder"   # a folder you already have keeps its owner
        # From inside, as Docker does: the folders above it don't have to be open for that user.
        (cd "$folder" && setpriv --reuid "$uid" --regid "$gid" --clear-groups test -w .) ||
            die "user $uid can't write to $folder ($key). Try: sudo chown -R $uid:$gid '$folder'"
    done
    install -d "$(setting DATA_FOLDER)"
    install -d -o "$uid" -g "$gid" \
        "$(setting DATA_FOLDER)"/{audiobookshelf,audiobookshelf/config,audiobookshelf/metadata,navidrome,fetch-data,sync,read4u}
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
    host=$(conf SERVER_ADDRESS)
    host=${host:-$(my_address)}
    say "Done. In Tympanicz, enter:"
    cat <<EOF
  Audiobookshelf   http://$host:13378   (your login)
  Navidrome        http://$host:4533    (your login)
  Get music        http://$host:8765    token: $(setting FETCH_TOKEN)
  YouTube          http://$host:3000
  Sync server      http://$host:8787    $1

Your files go in:
  Music            $(setting MUSIC_FOLDER)
  Books            $(setting BOOKS_FOLDER)
  Podcasts         $(setting PODCASTS_FOLDER)
  PDFs to read     $(setting PDF_FOLDER)    (Read4U makes audiobooks of them)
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
        find_conf
        get_code
        # Go on with the version that was just downloaded.
        TYMPANICZ_CODE_READY=1 TYMPANICZ_CONF=$CONF exec bash "$CODE/server/install.sh"
    fi
    cd "$CODE/server"
    local invite="new invite code: cd $CODE/server && sudo docker compose exec sync tympanicz-sync --create-invite" new=
    [ -f .env ] || new=1
    write_env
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
