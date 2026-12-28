#!/usr/bin/env bash
# Tests that the app can open https addresses on a connected Android device or emulator with internet: it starts with
# a made-up login for a real https site, and signs out only if that site's "401" gets through (certificate checked).
# Usage: https.sh APK (a debug build; the installed app and its data are replaced, so not on a phone in use).
set -euo pipefail
app=io.github.evelynnsrepos.tympanicz
conf=files/settings/tympanicz/Tympanicz.conf

adb wait-for-device
adb shell input keyevent KEYCODE_WAKEUP
adb uninstall "$app" > /dev/null 2>&1 || true
adb install "$1" > /dev/null
# The "?x=" turns the API path the app adds into a query, so any address that refuses a wrong login will do.
printf '[abs]\nserver="https://huggingface.co/api/repos/create?x="\nusername=nobody\ntoken=made-up-login\n' |
    adb shell -T "run-as $app sh -c 'mkdir -p $(dirname $conf) && cat > $conf'"
adb logcat -c
adb shell am start -W -n "$app/.media.MainActivity" > /dev/null
for _ in $(seq 30); do
    sleep 2
    settings=$(adb shell "run-as $app cat $conf")
    if grep -q "^server=.*huggingface" <<< "$settings" && ! grep -q made-up-login <<< "$settings"; then echo "ok: https works"; exit; fi
done
echo "FAIL: no answer over https"
adb logcat -d | grep -iE "ssl|tls|Tympanicz" | grep -v AppsFilter | tail -n 40
exit 1
