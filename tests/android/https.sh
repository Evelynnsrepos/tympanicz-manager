#!/usr/bin/env bash
# Tests logins and https on a connected Android device or emulator with internet. The app gets a made-up login for a
# real https site: without internet it has to stay signed in, also after a restart. With internet it signs out, but
# only if that site's "401" gets through (certificate checked).
# Usage: https.sh APK (a debug build; the installed app and its data are replaced, so not on a phone in use).
set -euo pipefail
. "$(dirname "$0")/lib.sh"
conf=files/settings/tympanicz/Tympanicz.conf

adb wait-for-device
adb shell input keyevent KEYCODE_WAKEUP
adb uninstall "$app" > /dev/null 2>&1 || true
adb install "$1" > /dev/null
# The "?x=" turns the API path the app adds into a query, so any address that refuses a wrong login will do.
printf '[abs]\nserver="https://huggingface.co/api/repos/create?x="\nusername=nobody\ntoken=made-up-login\n' |
    adb shell -T "run-as $app sh -c 'mkdir -p $(dirname $conf) && cat > $conf'"
adb logcat -c
trap 'adb shell cmd connectivity airplane-mode disable' EXIT
adb shell cmd connectivity airplane-mode enable
for start in first second; do
    open_app
    sleep 10
    adb shell pidof "$app" > /dev/null || fail "the app doesn't start without internet"
    adb shell am force-stop "$app"
    adb shell "run-as $app cat $conf" | grep -q made-up-login || fail "the login is gone after the $start start without internet"
done
echo "ok: starts without internet and stays signed in"
adb shell cmd connectivity airplane-mode disable
sleep 10
open_app
for _ in $(seq 30); do
    sleep 2
    settings=$(adb shell "run-as $app cat $conf")
    if grep -q "^server=.*huggingface" <<< "$settings" && ! grep -q made-up-login <<< "$settings"; then echo "ok: https works"; exit; fi
done
fail "no answer over https"
