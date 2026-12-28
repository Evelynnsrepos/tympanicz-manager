#!/usr/bin/env bash
# Tests playback outside the app's window on a connected Android device or emulator: first like Android Auto, with
# the app closed (Probe.java), then with the screen off. Usage: run.sh APK (a debug build; it is reinstalled and
# its data is replaced, so not on a phone in use). Needs ANDROID_SDK_ROOT with build-tools and a platform.
set -euo pipefail
apk=$(realpath "$1")
here=$(cd "$(dirname "$0")" && pwd)
app=io.github.evelynnsrepos.tympanicz
tools=$(ls -d "$ANDROID_SDK_ROOT"/build-tools/* | sort -V | tail -n 1)
platform=$(ls -d "$ANDROID_SDK_ROOT"/platforms/* | sort -V | tail -n 1)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

echo "== Build the test program"
javac --release 8 -nowarn -cp "$platform/android.jar" -d "$work/classes" $(find "$here/src" -name '*.java')
"$tools/d8" --min-api 28 --lib "$platform/android.jar" --output "$work" $(find "$work/classes" -name '*.class')
"$tools/aapt2" link -o "$work/probe.apk" --manifest "$here/AndroidManifest.xml" -I "$platform/android.jar" --min-sdk-version 28 --target-sdk-version 35
(cd "$work" && zip -q probe.apk classes.dex)
"$tools/zipalign" -f 4 "$work/probe.apk" "$work/aligned.apk"
keytool -genkeypair -keystore "$work/key" -storepass android -alias probe -keyalg RSA -dname CN=probe 2> /dev/null
cp "$apk" "$work/app.apk"
# Both get the same key: Android only lets a test program into an app with its own signature.
for file in app aligned; do "$tools/apksigner" sign --ks "$work/key" --ks-pass pass:android "$work/$file.apk"; done

echo "== A book of two minutes, as if it had been downloaded"
book=$work/files/media/tts_test
mkdir -p "$book"
python3 - "$book" <<'PY'
import array, json, math, sys, wave
for n in (1, 2):
    with wave.open(f"{sys.argv[1]}/{n}.wav", "wb") as w:
        w.setparams((1, 2, 22050, 0, "NONE", ""))
        w.writeframes(array.array("h", (int(6000 * math.sin(i * 0.06)) for i in range(60 * 22050))).tobytes())
json.dump({"itemId": "tts_test", "episodeId": "", "title": "Test book", "author": "Nobody", "mediaType": "book", "duration": 120,
           "tracks": [{"file": f"{n}.wav", "startOffset": 60 * (n - 1), "duration": 60} for n in (1, 2)],
           "chapters": [{"start": 0, "end": 60, "title": "One"}, {"start": 60, "end": 120, "title": "Two"}]},
          open(f"{sys.argv[1]}/meta.json", "w"))
PY
cp "$here/../../packaging/android/res/mipmap-xxxhdpi/ic_launcher.png" "$book/cover.jpg"

adb wait-for-device
adb uninstall "$app.probe" > /dev/null 2>&1 || true
adb uninstall "$app" > /dev/null 2>&1 || true
adb install "$work/app.apk" > /dev/null
adb install "$work/aligned.apk" > /dev/null
tar -C "$work" -cf "$work/files.tar" files
adb push "$work/files.tar" /data/local/tmp/tympanicz.tar > /dev/null
adb shell "chmod 644 /data/local/tmp/tympanicz.tar; run-as $app tar -xf /data/local/tmp/tympanicz.tar"
adb logcat -c

fail() { echo "FAIL: $1"; adb logcat -d | grep -E "Tympanicz|tympanicz|Qt|AndroidRuntime|DEBUG|AudioHardening|ActivityManager.*$app" | grep -v AppsFilter | tail -n 150; exit 1; }
session() { adb shell dumpsys media_session | grep -A 40 "tympanicz" || true; }
playing() { session | grep -qE "state=(PLAYING\(3\)|3)[,}]"; }
wait_for() { for _ in $(seq "$1"); do "$2" && return 0; sleep 1; done; return 1; }

adb shell cmd audio set-enable-hardening enable 2>&1 | head -n 3 || true   # Android 17: treat this app like a new one
silenced() { grep -iE "AudioHardening.*$app"; }   # Android 17 mutes what it thinks nobody asked for

echo "== Like Android Auto, with the app closed"
adb shell am instrument -w "$app.probe/.Probe" | tee "$work/probe.log"
grep -q "PROBE ok: all" "$work/probe.log" || fail "Android Auto test"
adb logcat -d | sed '/ Probe *: finished/,$d' | silenced && fail "Android silenced it"

echo "== With the window, then with the screen off"
adb shell am force-stop "$app"
adb logcat -c
adb shell am start -W -n "$app/.media.MainActivity" > /dev/null
sleep 8
adb shell am start-foreground-service -n "$app/.media.MediaService" -a play > /dev/null
wait_for 30 playing || { session; fail "play with the window open"; }
adb shell dumpsys activity services "$app" | grep -qE "isForeground=true" || fail "no foreground service"
adb shell dumpsys notification --noredact | grep -q "pkg=$app" || fail "no notification"
adb shell input keyevent KEYCODE_SLEEP
sleep 40
playing || { session; fail "stopped with the screen off"; }
adb shell dumpsys audio | grep -E "tympanicz|AudioHardening" | tail -n 10 || true
adb shell cmd media_session dispatch pause
not_playing() { ! playing; }
wait_for 10 not_playing || fail "headset pause"
adb shell cmd media_session dispatch play
wait_for 10 playing || fail "headset play with the screen off"
adb logcat -d | silenced && fail "Android silenced it"
echo "ok: plays on with the screen off, and the headset buttons work"

echo "== The back button"
shot() { adb exec-out screencap -p > "${SHOTS:-$work}/$1.png"; }
in_front() { adb shell dumpsys activity activities | grep -E "(top|m)ResumedActivity" | grep -q "$app/"; }
back() { adb shell input keyevent KEYCODE_BACK; sleep 2; }
tap() { adb shell input tap $((width * $1 / 100)) $((height * $2 / 100)); sleep 2; }
mkdir -p "${SHOTS:-$work}"
adb shell input keyevent KEYCODE_WAKEUP
adb shell wm dismiss-keyguard
adb shell am force-stop "$app"
adb logcat -c
adb shell am start -W -n "$app/.media.MainActivity" -e applicationArguments --ui-test > /dev/null   # the pages, without the setup
sleep 10
adb shell am start-foreground-service -n "$app/.media.MediaService" -a play > /dev/null
wait_for 30 playing || { session; shot no-play; fail "play for the back button"; }
pid=$(adb shell pidof "$app")
read -r width height <<< "$(adb shell wm size | tail -n 1 | sed 's/.*: //; s/x/ /')"
sleep 2; shot back-1-home
tap 30 "${DOCK:-91}"; shot back-2-library
tap 50 "${DOCK:-91}"; shot back-3-music
tap 40 "${MINI:-82}"; shot back-4-player
back; shot back-5-music; in_front || fail "back in the player closed the app"
back; shot back-6-library; in_front || fail "back on the third page closed the app"
back; shot back-7-home; in_front || fail "back on the second page closed the app"
back; in_front && fail "back on the first page did not leave the app"
[ "$(adb shell pidof "$app")" = "$pid" ] || fail "back on the first page quit the app"
playing || fail "back on the first page stopped the playback"
echo "ok: back retraces the pages, then leaves the app playing"
