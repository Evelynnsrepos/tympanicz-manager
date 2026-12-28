#!/usr/bin/env bash
# Updates Tympanicz on a phone connected over USB, and keeps logins, settings and downloads even if the installed
# app was signed with another key (every build before the permanent key). Usage: update.sh APK. Needs adb.
# Guide: "Android" in docs/INSTALL.md. Test: tests/android/update.sh.
set -euo pipefail
apk=$1
app=io.github.evelynnsrepos.tympanicz
# Everything in the app's private folder that can't be made again.
data='$(ls -A | grep -vxE "cache|code_cache|lib")'
inside() { adb $1 "run-as $app sh -c '$2'"; }   # works because our builds are debuggable

[ -s "$apk" ] || { echo "$apk is missing or empty."; exit 1; }
adb get-state > /dev/null
if result=$(adb install -r "$apk" 2>&1); then echo "Updated."; exit; fi
grep -q INSTALL_FAILED_UPDATE_INCOMPATIBLE <<< "$result" || { echo "$result"; exit 1; }

backup=$PWD/tympanicz-phone-$(date +%Y%m%d-%H%M%S).tar
umask 077   # it holds logins
echo "The installed app has another key. Copying its data to $backup ..."
adb shell am force-stop "$app"
count=$(inside shell "find $data -type f | wc -l" | tr -d '[:space:]')
# "shell -T" and not exec-out and exec-in: those can stop early without an error.
inside "shell -n -T" "tar -cf - $data" > "$backup" || { echo "Copying failed. Nothing was changed on the phone."; exit 1; }
saved=$(tar -tf "$backup" | grep -vc '/$') || saved=0
if [ "$count" -lt 1 ] || [ "$saved" -lt "$count" ]; then
    echo "Only $saved of $count files were copied. Nothing was changed on the phone."
    exit 1
fi

trap 'echo "That did not work. Your data is safe in $backup, keep that file."' ERR
echo "Replacing the app ..."
adb uninstall "$app" > /dev/null
adb install "$apk" > /dev/null
echo "Putting the data back ..."
adb shell am force-stop "$app"
inside "shell -T" "tar -xf -" < "$backup"
now=$(inside shell "find $data -type f | wc -l" | tr -d '[:space:]')
[ "$now" -ge "$count" ]
echo "Done, $count files kept. Open Tympanicz to check, then delete $backup: it holds your logins."
