#!/usr/bin/env bash
# Tests app updates on a connected Android device or emulator: same key installs over the old app, another key goes
# through scripts/android/update.sh without losing data. Usage: update.sh APK (a debug build; the installed app and
# its data are replaced, so not on a phone in use). Needs ANDROID_SDK_ROOT with build-tools.
set -euo pipefail
apk=$(realpath "$1")
update=$(cd "$(dirname "$0")/../../scripts/android" && pwd)/update.sh
app=io.github.evelynnsrepos.tympanicz
tools=$(ls -d "$ANDROID_SDK_ROOT"/build-tools/* | sort -V | tail -n 1)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"

for key in old new; do
    keytool -genkeypair -keystore "$key" -storepass android -alias "$key" -keyalg RSA -dname "CN=$key" 2> /dev/null
    "$tools/apksigner" sign --ks "$key" --ks-pass pass:android --out "$key.apk" "$apk"
done
sums() { adb shell "run-as $app sh -c 'find files shared_prefs -type f -exec sha256sum {} +'" | sort; }

adb wait-for-device
adb uninstall "$app" > /dev/null 2>&1 || true
adb install old.apk > /dev/null
adb shell am start -W -n "$app/.media.MainActivity" > /dev/null   # the app writes its own settings
sleep 15
adb shell am force-stop "$app"
adb shell "run-as $app sh -c 'mkdir -p \"files/media/a book\" shared_prefs && head -c 30000000 /dev/urandom > \"files/media/a book/1.mp3\" && echo login > files/.hidden && echo x > shared_prefs/x.xml'"
sums > before
cat before

echo "== Another key"
if adb install -r new.apk > /dev/null 2>&1; then echo "FAIL: Android took another key"; exit 1; fi
for key in new old new old new; do   # a copy that stops early only shows up now and then
    "$update" $key.apk
    sums > after
    diff before after || { echo "FAIL: data changed"; exit 1; }
done

echo "== Same key"
"$update" new.apk | grep -x "Updated."
sums | diff before - || { echo "FAIL: data changed"; exit 1; }
adb shell am start -W -n "$app/.media.MainActivity" > /dev/null
sleep 10
adb shell pidof "$app" > /dev/null || { echo "FAIL: the app doesn't start with the moved data"; exit 1; }
echo "ok: updates keep the data"
