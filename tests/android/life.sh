#!/usr/bin/env bash
# Tests what happens to a phone while the app plays: turned sideways and back, dark mode, bigger text and display,
# then thousands of random touches. The app has to go on playing and must never crash or restart.
# Usage: life.sh, right after run.sh (it plays run.sh's test book). Not on a phone in use.
set -euo pipefail
. "$(dirname "$0")/lib.sh"

reset() {
    adb shell settings put system user_rotation 0
    adb shell settings put system font_scale 1.0
    adb shell cmd uimode night no > /dev/null
    adb shell wm density reset
}
trap reset EXIT
still_fine() {
    sleep 4
    shot "life-$1"
    [ "$(adb shell pidof "$app")" = "$pid" ] || fail "$1: the app crashed or restarted"
    in_front || fail "$1: the app is gone from the screen"
    playing || fail "$1: the playback stopped"
    echo "ok: $1"
}
turned() { shot life-sideways; sideways "$shots/life-sideways.png"; }
sideways() { python3 -c 'import struct, sys; w, h = struct.unpack(">II", open(sys.argv[1], "rb").read(24)[16:]); sys.exit(w <= h)' "$1"; }

echo "== Turning the phone and changing its settings while playing"
adb shell input keyevent KEYCODE_WAKEUP
adb shell wm dismiss-keyguard
adb shell am force-stop "$app"
adb logcat -c
adb logcat -b crash -c
adb shell settings put system accelerometer_rotation 0
adb shell settings put system user_rotation 0
open_app
sleep 10
play
wait_for 30 playing || fail "play"
pid=$(adb shell pidof "$app")
adb shell settings put system user_rotation 1
wait_for 20 turned || fail "the app did not turn with the phone"
still_fine sideways
adb shell settings put system user_rotation 3
still_fine sideways-the-other-way
adb shell settings put system user_rotation 0
still_fine upright-again
adb shell cmd uimode night yes > /dev/null
still_fine dark-mode
adb shell settings put system font_scale 1.5
still_fine big-text
adb shell wm density $(($(adb shell wm density | grep -oE '[0-9]+' | head -n 1) * 5 / 4))
still_fine big-display
reset

echo "== Random touches"
crashed() { adb logcat -d -b crash | grep -q "$app"; }
for seed in 1 2 3; do
    log=$(adb shell monkey -p "$app" -s "$seed" --throttle 40 --pct-syskeys 0 --pct-rotation 5 --pct-anyevent 0 2000 2>&1) || true
    if crashed || grep -qE "CRASH|NOT RESPONDING" <<< "$log"; then
        grep -E "CRASH|NOT RESPONDING|^//" <<< "$log" | head -n 40 || true
        adb logcat -d -b crash | tail -n 80
        fail "random touches, seed $seed"
    fi
    echo "ok: 2000 random touches, seed $seed"
done
adb shell am force-stop "$app"
open_app
sleep 8
adb shell pidof "$app" > /dev/null || fail "the app doesn't start again after the random touches"
echo "ok: starts again"
