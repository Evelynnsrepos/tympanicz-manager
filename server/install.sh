#!/usr/bin/env bash
# Sets up a whole Tympanicz server: Audiobookshelf, Navidrome, the music downloader, Read4U, Invidious
# and the sync server, all in Docker, on any Linux distro. It reads the folders, address and login from
# tympanicz.conf next to it. Run it again to update everything:  sudo bash install.sh
set -euo pipefail

REPO=${TYMPANICZ_REPO:-https://github.com/Evelynnsrepos/tympanicz-manager}
BRANCH=${TYMPANICZ_BRANCH:-main}
CODE=${TYMPANICZ_CODE:-/opt/tympanicz-manager}
FOLDER=${TYMPANICZ_FOLDER:-/srv/tympanicz}   # for the folders that tympanicz.conf doesn't name
READ4U=https://github.com/Evelynnsrepos/Reed4U
CONF=${TYMPANICZ_CONF:-}

say() { printf '\n\033[1m%s\033[0m\n' "$*"; }
die() { echo "Error: $*" >&2; exit 1; }

# --- Docker and git, on any distro ---

package_manager() {
    local m
    for m in apt-get dnf yum pacman zypper apk; do
        if command -v "$m" >/dev/null; then echo "$m"; return; fi
    done
}

packages() {
    case $(package_manager) in
        apt-get) apt-get update -q && DEBIAN_FRONTEND=noninteractive apt-get install -yq "$@" ;;
        dnf) dnf install -yq "$@" ;;
        yum) yum install -yq "$@" ;;
        pacman) pacman -S --needed --noconfirm "$@" ;;
        zypper) zypper --non-interactive install "$@" ;;
        apk) apk add -q "$@" ;;
        *) return 1 ;;
    esac
}

# Docker's own installer. It knows Debian, Ubuntu, Fedora, the RHEL family and many distros based on them.
official_docker() {
    local script status=0
    script=$(mktemp)
    curl -fsSL https://get.docker.com -o "$script" && sh "$script" || status=$?
    rm -f "$script"
    return "$status"
}

distro_docker() {
    case $(package_manager) in
        apt-get) packages docker.io docker-buildx && { packages docker-compose-v2 || packages docker-compose; } ;;
        dnf|yum) packages moby-engine docker-compose docker-buildx ;;
        apk) packages docker docker-cli-compose docker-cli-buildx ;;
        *) packages docker docker-compose docker-buildx ;;
    esac
}

has_docker() { docker compose version && docker buildx version; } >/dev/null 2>&1

get_docker() {
    has_docker && return
    [ ! -e /etc/NIXOS ] || die "on NixOS set virtualisation.docker.enable = true; and rebuild first"
    say "Installing Docker"
    # Only where there is no Docker yet: its packages clash with the distro's own.
    case $(package_manager) in
        apt-get|dnf|yum) command -v docker >/dev/null || official_docker || true ;;
    esac
    has_docker || distro_docker || true
    has_docker || die "couldn't install Docker here. Install Docker with its compose and buildx plugins the way your distro does it (on Arch update the system first: pacman -Syu), then run this again"
}

start_docker() {
    [[ $(docker --version 2>/dev/null) != *[Pp]odman* ]] || die "this needs Docker itself, and 'docker' is Podman here"
    docker info >/dev/null 2>&1 && return
    if [ -d /run/systemd/system ]; then
        systemctl enable --now docker
    elif command -v rc-update >/dev/null; then
        rc-update add docker default
        rc-service docker start
    fi
    for _ in {1..30}; do
        docker info >/dev/null 2>&1 && return
        sleep 1
    done
    die "Docker is installed but not running. Start it, then run this again"
}

get_tools() {
    local missing=()   # only those: a curl that is there already can clash with the full package
    command -v git >/dev/null || missing+=(git)
    command -v curl >/dev/null || missing+=(curl)
    if [ ${#missing[@]} -gt 0 ]; then
        packages "${missing[@]}" ca-certificates || die "couldn't install git and curl. Install them, then run this again"
    fi
    get_docker
}

get_code() {
    say "Getting Tympanicz"
    if [ -d "$CODE/.git" ]; then
        git -C "$CODE" pull --ff-only -q
    else
        git clone -q --depth 1 --branch "$BRANCH" "$REPO" "$CODE"
    fi
}

# --- Settings ---

# Runs a small program from the image that the nightly updates use too, so the system needs none of them.
small() { local program=$1; shift; docker run --rm --security-opt label=disable --entrypoint "$program" "$@"; }

random() { head -c "$1" /dev/urandom | od -An -v -tx1 | tr -d ' \n'; }

is_private() { [[ $1 =~ ^(10\.|192\.168\.|172\.(1[6-9]|2[0-9]|3[01])\.) ]]; }
my_address() { small ip --network host docker:cli -4 route get 1.1.1.1 | sed -n 's/.* src \([0-9.]*\).*/\1/p'; }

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
        password=$(random 10)
        echo "Password: $password   <- write this down"
    fi
    [ ${#password} -ge 10 ] || die "the password needs 10 or more characters"
    put NAVIDROME_USER "${user:-tympanicz}"
    put NAVIDROME_PASSWORD "$password"
}

write_env() {
    local bind=127.0.0.1 home newest
    [ -f .env ] || (umask 077; echo "# Written by install.sh. What each line means: .env.example" > .env)
    folder_settings
    login_settings
    # A public address means a rented server: nothing may be open to the internet without https.
    home=$(conf HOME_NETWORK)
    if [ "$home" != no ] && is_private "$(my_address)"; then bind=0.0.0.0; fi
    if [ -n "$home" ]; then put BIND_ADDRESS "$bind"; else put_new BIND_ADDRESS "$bind"; fi
    put_new FETCH_TOKEN "$(random 24)"
    if [ "$(conf MAKE_ACCOUNTS)" = no ]; then put ACCOUNTS_TOKEN ""; else put_new ACCOUNTS_TOKEN "$(random 24)"; fi
    put_new INVIDIOUS_COMPANION_KEY "$(random 8)"
    put_new INVIDIOUS_HMAC_KEY "$(random 8)"
    put_new PUID "${SUDO_UID:-1000}"
    put_new PGID "${SUDO_GID:-1000}"
    [ -z "$(conf READ4U_WHOLE_BOOK)" ] || put READ4U_WHOLE_BOOK "$(conf READ4U_WHOLE_BOOK)"
    graphics_card
    case $(conf TAILSCALE) in
        yes) put COMPOSE_PROFILES tailscale ;;
        no) put COMPOSE_PROFILES "" ;;
    esac
    # For the hour of the nightly updates: +0100 is written LOC-01:00 there.
    put TIMEZONE "LOC$(date +%z | sed 's/+/_/; s/-/+/; s/_/-/; s/..$/:&/')"
    # The exact version, so Docker builds Read4U again only when there is a new one.
    newest=$(git ls-remote "$READ4U" refs/heads/stable | cut -f 1)
    [ -z "$newest" ] || put READ4U_COMMIT "$newest"
}

nvidia_works() { [[ $(docker info --format '{{range $name, $_ := .Runtimes}}{{$name}} {{end}}') == *nvidia* ]] && [ -e /dev/nvidiactl ]; }

# Which card Read4U speaks on. PyTorch is another download for each kind.
graphics_card() {
    local card
    card=$(conf READ4U_GRAPHICS_CARD)
    case ${card:-auto} in
        auto) if nvidia_works; then card=nvidia; else card=no; fi ;;
        nvidia) nvidia_works || die "READ4U_GRAPHICS_CARD=nvidia needs NVIDIA's driver and Container Toolkit: https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/install-guide.html" ;;
        amd) [ -e /dev/kfd ] || die "READ4U_GRAPHICS_CARD=amd: this server has no AMD card that ROCm can use (no /dev/kfd)" ;;
        no) ;;
        *) die "READ4U_GRAPHICS_CARD in tympanicz.conf is auto, nvidia, amd or no" ;;
    esac
    case $card in
        nvidia) put TORCH_INDEX https://pypi.org/simple ;;
        amd)
            put TORCH_INDEX https://download.pytorch.org/whl/rocm7.2
            put KFD_GROUP "$(stat -c %g /dev/kfd)"
            ;;
        *) put TORCH_INDEX https://download.pytorch.org/whl/cpu ;;
    esac
    sed -i '/^COMPOSE_FILE=/d' .env   # an earlier version of this script chose the files that way
    # Docker reads this name by itself, from any folder and also in the updater container.
    local extra=docker-compose.override.yml
    if [ -L "$extra" ]; then rm "$extra"; fi
    [ "$card" = no ] || [ ! -e "$extra" ] || die "a graphics card needs the name $PWD/$extra, which is your own file. Add what is in gpu-$card.yml to it and set READ4U_GRAPHICS_CARD=no"
    [ "$card" = no ] || ln -s "gpu-$card.yml" "$extra"
}

make_folders() {
    local key folder uid gid
    uid=$(setting PUID) gid=$(setting PGID)
    for key in BOOKS_FOLDER PODCASTS_FOLDER MUSIC_FOLDER PDF_FOLDER; do
        folder=$(setting "$key")
        [ -d "$folder" ] || install -d -o "$uid" -g "$gid" "$folder"   # a folder you already have keeps its owner
        small test --user "$uid:$gid" -v "$folder:/folder" docker:cli -w /folder ||
            die "user $uid can't write to $folder ($key). Try: sudo chown -R $uid:$gid '$folder'"
    done
    install -d -m 700 "$(setting DATA_FOLDER)"   # logins and databases: not for other users of this machine
    install -d -o "$uid" -g "$gid" \
        "$(setting DATA_FOLDER)"/{audiobookshelf,audiobookshelf/config,audiobookshelf/metadata,navidrome,fetch-data,sync,read4u,tailscale}
}

# Older versions of this script used a systemd timer for the nightly updates; now the updater container does it.
remove_old_timer() {
    [ -e /etc/systemd/system/tympanicz-youtube.timer ] || return 0
    systemctl disable --now tympanicz-youtube.timer
    rm -f /etc/systemd/system/tympanicz-youtube.{timer,service}
    systemctl daemon-reload
}

# One line of what Tailscale says about itself, such as BackendState.
tailscale_says() {
    docker compose exec -T tailscale tailscale --socket /tmp/tailscaled.sock status --json 2>/dev/null |
        sed -n "s/^  \"$1\": \"\(.*\)\",\{0,1\}\$/\1/p" || true
}

# The one step that needs a person: signing in with a browser, once. Goes on by itself after that.
tailscale_login() {
    if [ "$(setting COMPOSE_PROFILES)" != tailscale ]; then
        docker compose --profile tailscale rm -sf tailscale >/dev/null 2>&1 || true   # it was on before
        return
    fi
    local shown="" link end=$((SECONDS + 600))
    while [ "$(tailscale_says BackendState)" != Running ]; do
        link=$(tailscale_says AuthURL)
        if [ -n "$link" ] && [ "$link" != "$shown" ]; then
            shown=$link
            say "Tailscale: open this link in a browser on any device and sign in (waiting up to 10 minutes)"
            echo "  $link"
        fi
        if [ "$SECONDS" -gt "$end" ]; then
            echo "Not signed in to Tailscale yet. Everything else is ready; run this script again to sign in."
            return
        fi
        sleep 3
    done
}

# The server's name in your Tailscale network, once https is on there.
tailscale_name() {
    docker compose exec -T tailscale tailscale --socket /tmp/tailscaled.sock status --json 2>/dev/null |
        tr -d ' \n' | sed -n 's/.*"CertDomains":\["\([^"]*\)".*/\1/p' || true
}

tailscale_summary() {
    [ "$(setting COMPOSE_PROFILES)" = tailscale ] && [ "$(tailscale_says BackendState)" = Running ] || return 0
    local name
    name=$(tailscale_name)
    echo
    if [ -z "$name" ]; then
        echo "Tailscale: turn on MagicDNS and HTTPS Certificates at https://login.tailscale.com/admin/dns"
        echo "Then run this script again to see the addresses for away from home."
        return
    fi
    cat <<EOF
On your devices with Tailscale, at home and away, use these instead:
  Audiobookshelf   https://$name:23378
  Navidrome        https://$name:14533
  Get music        https://$name:18765
  YouTube          https://$name:13000
  Sync server      https://$name:18787
EOF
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
        echo "These only answer on the server itself: HOME_NETWORK is no, or this server has a public address."
        [ "$(setting COMPOSE_PROFILES)" = tailscale ] || echo "To reach them from your devices, set TAILSCALE=yes in tympanicz.conf and run this again."
    fi
}

main() {
    [ "$(id -u)" = 0 ] || die "run it with sudo"
    if [ -z "${TYMPANICZ_CODE_READY:-}" ]; then
        find_conf
        get_tools
        get_code
        # Go on with the version that was just downloaded.
        TYMPANICZ_CODE_READY=1 TYMPANICZ_CONF=$CONF exec bash "$CODE/server/install.sh"
    fi
    start_docker
    cd "$CODE/server"
    local invite="new invite code: cd $CODE/server && sudo docker compose exec sync tympanicz-sync --create-invite" new=
    [ -f .env ] || new=1
    write_env
    make_folders
    say "Downloading and starting everything (10 minutes or so the first time)"
    docker compose pull -q --ignore-buildable
    # Until the logins exist, anybody who opens the page could make themselves the owner: not on the network yet.
    [ -z "$new" ] || BIND_ADDRESS=127.0.0.1 docker compose up -d --build
    [ -z "$new" ] || docker compose exec -T fetch python -m tympanicz_fetch.first_run
    docker compose up -d --build --remove-orphans
    docker compose exec -T fetch python -m tympanicz_fetch.first_run
    remove_old_timer
    tailscale_login
    [ -z "$new" ] || invite="invite code: $(docker compose exec -T sync tympanicz-sync --create-invite)"
    summary "$invite"
    tailscale_summary
}

# Not when another script loads this one, as the tests do.
if [ "${BASH_SOURCE[0]:-$0}" = "$0" ]; then main "$@"; fi
