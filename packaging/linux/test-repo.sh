#!/usr/bin/env bash
# Installs Tympanicz from a repo made by build-repo.sh with the distro's own package manager and
# starts it. Run it in a fresh container, so a missing dependency shows up:
#   docker run --rm -v "$PWD":/src debian:13 /src/packaging/linux/test-repo.sh /src/build-repo
set -euo pipefail

repo=$(cd "${1:?usage: test-repo.sh <repo folder>}" && pwd)
. /etc/os-release

case $ID in
    debian|ubuntu)
        echo "deb [arch=amd64 trusted=yes] file:$repo/apt $VERSION_CODENAME main" > /etc/apt/sources.list.d/tympanicz.list
        apt-get update -q
        DEBIAN_FRONTEND=noninteractive apt-get install -yq --no-install-recommends tympanicz ;;
    fedora)
        sed "s|^baseurl=.*/rpm/|baseurl=file://$repo/rpm/|" "$repo/rpm/tympanicz.repo" > /etc/yum.repos.d/tympanicz.repo
        dnf install -yq --setopt=install_weak_deps=False tympanicz ;;
    arch)
        printf '[tympanicz]\nSigLevel = Optional TrustAll\nServer = file://%s/arch\n' "$repo" >> /etc/pacman.conf
        pacman -Syu --noconfirm tympanicz ;;
esac

# The app stays open, so timeout ending it (124) is the good result.
status=0
QT_QPA_PLATFORM=offscreen timeout 8 tympanicz --ui-test 2> /tmp/log || status=$?
cat /tmp/log
[ "$status" = 124 ] || { echo "tympanicz stopped by itself ($status)"; exit 1; }
! grep -E '\.qml:[0-9]+|is not installed|is not a type|ReferenceError|TypeError' /tmp/log
