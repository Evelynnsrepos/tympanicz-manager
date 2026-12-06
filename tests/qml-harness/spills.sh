#!/usr/bin/env bash
# spills.sh: runs the app's flow walk (qml/UiWalk.qml with SpillCheck.qml) in the QML harness, with
# sample data on screen, at phone (2.75x and 3x), tablet and desktop sizes, plus the setup steps.
# Fails if anything spills past the screen edge, a walk does not finish, or QML throws.
# Needs: python3 with PySide6, xvfb-run. Usage: tests/qml-harness/spills.sh [theme]   (default signal)
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
THEME=${1:-signal}
LOGS=${HARNESS_TMP:-/tmp/qml-harness}/logs
mkdir -p "$LOGS"
fail=0
walk() {   # name width height scale app-args [run.py args]
  local n=$1 w=$2 h=$3 s=$4 args=$5; shift 5
  HARNESS_ARG="$args" QT_SCALE_FACTOR=$s QT_QPA_PLATFORM=xcb timeout 240 xvfb-run -a -s "-screen 0 2400x1600x24" \
    python3 -I -u "$HERE/run.py" "$REPO/themes/$THEME.json" "$LOGS/$n.png" --w "$w" --h "$h" --wait 230000 "$@" > "$LOGS/$n.log" 2>&1
  local spills; spills=$(grep -c "spill on" "$LOGS/$n.log")
  echo "$n (${w}x${h} at ${s}x): $spills spills"
  grep "spill on" "$LOGS/$n.log" | sed 's/^qml: //'
  if [ "$spills" -gt 0 ]; then fail=1; fi
  if ! grep -q "ui-walk: done" "$LOGS/$n.log"; then echo "$n: walk did not finish"; tail -20 "$LOGS/$n.log"; fail=1; fi
  if grep -q "Traceback\|ReferenceError" "$LOGS/$n.log"; then echo "$n: errors"; grep -A3 "Traceback\|ReferenceError" "$LOGS/$n.log" | head -20; fail=1; fi
}
walk phone      393 842  2.75 "--ui-test --ui-walk" --mobile
walk phone-3x   360 780  3    "--ui-test --ui-walk" --mobile
walk tablet     700 1000 1    "--ui-test --ui-walk" --mobile
walk desktop-narrow 1024 700 1 "--ui-test --ui-walk"
walk desktop    1440 900 1    "--ui-test --ui-walk"
walk setup-phone 393 842 2.75 "--setup-test --ui-walk" --mobile
walk setup-desktop 1024 700 1 "--setup-test --ui-walk"
exit $fail
