# Shared by the scripts in this folder: is the app in front, is it playing, screenshots, and how a test fails.
app=io.github.evelynnsrepos.tympanicz
shots=${SHOTS:-$(mktemp -d)}
mkdir -p "$shots"

shot() { adb exec-out screencap -p > "$shots/$1.png"; }
fail() {
    echo "FAIL: $1"
    shot "fail-$(basename "$0" .sh)" || true
    adb logcat -d | grep -E "Tympanicz|tympanicz|Qt|AndroidRuntime|DEBUG|AudioHardening|ActivityManager.*$app" | grep -v AppsFilter | tail -n 150
    exit 1
}
session() { adb shell dumpsys media_session | grep -A 40 "tympanicz" || true; }
playing() { session | grep -qE "state=(PLAYING\(3\)|3)[,}]"; }
wait_for() { for _ in $(seq "$1"); do "$2" && return 0; sleep 1; done; return 1; }
in_front() { adb shell dumpsys activity activities | grep -E "(top|m)ResumedActivity" | grep -q "$app/"; }
# Opens the window on the normal pages, without the setup.
open_app() { adb shell am start -W -n "$app/.media.MainActivity" -e applicationArguments --ui-test > /dev/null; }
play() { adb shell am start-foreground-service -n "$app/.media.MediaService" -a play > /dev/null; }
