#!/usr/bin/env bash
# Makes the permanent key that signs the Android app and stores it as the repo's ANDROID_KEY secret. Run once, on
# the owner's computer (needs openssl, and gh signed in). Running it again uploads the same key again.
# Android only installs an update signed with the key of the installed app, so losing the key breaks updates for good.
set -euo pipefail
umask 077
repo=Evelynnsrepos/tympanicz-manager
key=${XDG_DATA_HOME:-$HOME/.local/share}/tympanicz-signing/android.p12

secrets=$(gh secret list --repo "$repo")   # stops here if gh isn't signed in
if [ ! -e "$key" ]; then
    if grep -q "^ANDROID_KEY[[:space:]]" <<< "$secrets"; then
        echo "The repo already has a key, but $key is missing. Put your backup there; a new key would break updates."
        exit 1
    fi
    mkdir -p "$(dirname "$key")"
    work=$(mktemp -d)
    trap 'rm -rf "$work"' EXIT
    openssl req -x509 -newkey rsa:4096 -nodes -days 18000 -subj /CN=Tympanicz -keyout "$work/key" -out "$work/cert" 2> /dev/null
    # The password is public (Java wants one): what has to stay secret is the file.
    openssl pkcs12 -export -name tympanicz -inkey "$work/key" -in "$work/cert" -passout pass:tympanicz -out "$work/p12"
    mv -n "$work/p12" "$key"
fi
openssl pkcs12 -in "$key" -passin pass:tympanicz -nokeys 2> /dev/null | openssl x509 -noout -fingerprint -sha256
base64 < "$key" | gh secret set ANDROID_KEY --repo "$repo"
echo "Done. Keep a copy of $key somewhere safe, and never share it."
