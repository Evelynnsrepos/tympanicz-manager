#!/usr/bin/env bash
# Builds Tympanicz for the distro it runs on (Debian, Ubuntu, Fedora or Arch) and writes a ready
# package repo for it. Installs build tools, so run it as root in a throwaway container:
#   docker run --rm -v "$PWD":/src debian:13 /src/packaging/linux/build-repo.sh /src/build-repo
# RELEASE=<n> sets the package release number; a higher one is offered as an update.
set -euo pipefail

out=${1:?usage: build-repo.sh <output folder>}
src=$(cd "$(dirname "$0")/../.." && pwd)
release=${RELEASE:-1}
. /etc/os-release
work=$(mktemp -d)

build() {
    cmake -S "$src" -B "$work" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
        -DTYMPANICZ_SYSTEM_KEYCHAIN=ON
    cmake --build "$work"
}

apt_repo() {
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -q
    apt-get install -yq --no-install-recommends cmake ninja-build g++ file dpkg-dev pkg-config apt-utils \
        qt6-base-dev qt6-declarative-dev qt6-multimedia-dev qt6-speech-dev qtkeychain-qt6-dev zlib1g-dev libarchive-dev
    build
    local pool=pool/$VERSION_CODENAME dist=dists/$VERSION_CODENAME
    mkdir -p "$out/apt/$pool" "$out/apt/$dist/main/binary-amd64"
    cpack --config "$work/CPackConfig.cmake" -G DEB -B "$work/pkg" -D CPACK_DEBIAN_PACKAGE_RELEASE="$release"
    cp "$work"/pkg/*.deb "$out/apt/$pool/"
    cd "$out/apt"
    apt-ftparchive packages "$pool" > "$dist/main/binary-amd64/Packages"
    gzip -k "$dist/main/binary-amd64/Packages"
    apt-ftparchive -o APT::FTPArchive::Release::Origin=Tympanicz -o APT::FTPArchive::Release::Label=Tympanicz \
        -o "APT::FTPArchive::Release::Suite=$VERSION_CODENAME" \
        -o "APT::FTPArchive::Release::Codename=$VERSION_CODENAME" \
        -o APT::FTPArchive::Release::Components=main -o APT::FTPArchive::Release::Architectures=amd64 \
        release "$dist" > "$work/Release"
    cp "$work/Release" "$dist/Release"
}

rpm_repo() {
    dnf install -yq cmake ninja-build gcc-c++ rpm-build createrepo_c qt6-qtbase-devel qt6-qtdeclarative-devel \
        qt6-qtmultimedia-devel qt6-qtspeech-devel qtkeychain-qt6-devel zlib-devel libarchive-devel
    build
    mkdir -p "$out/rpm/fedora-$VERSION_ID"
    cpack --config "$work/CPackConfig.cmake" -G RPM -B "$work/pkg" -D CPACK_RPM_PACKAGE_RELEASE="$release"
    cp "$work"/pkg/*.rpm "$out/rpm/fedora-$VERSION_ID/"
    createrepo_c "$out/rpm/fedora-$VERSION_ID"
    cp "$src/packaging/linux/tympanicz.repo" "$out/rpm/"
}

arch_repo() {
    pacman -Syu --noconfirm --needed base-devel
    # makepkg refuses to run as root.
    useradd -m builder
    echo 'builder ALL=(ALL) NOPASSWD: ALL' > /etc/sudoers.d/builder
    chown builder "$work"
    mkdir -p "$out/arch"
    cd "$src/packaging/arch"
    sudo -u builder env PKGDEST="$work/pkg" BUILDDIR="$work/build" SRCDEST="$work" PKGREL="$release" \
        bash -c 'mkdir -p "$PKGDEST" && makepkg --syncdeps --noconfirm'
    cp "$work"/pkg/tympanicz-[0-9]*.pkg.tar.zst "$out/arch/"
    repo-add "$out/arch/tympanicz.db.tar.gz" "$out"/arch/*.pkg.tar.zst
}

mkdir -p "$out"
out=$(cd "$out" && pwd)
case $ID in
    debian|ubuntu) apt_repo ;;
    fedora) rpm_repo ;;
    arch) arch_repo ;;
    *) echo "No package for $ID yet" >&2; exit 1 ;;
esac
