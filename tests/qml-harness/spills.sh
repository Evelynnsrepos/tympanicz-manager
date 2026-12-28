#!/usr/bin/env bash
# spills.sh: runs the app's flow walk (qml/UiWalk.qml with SpillCheck.qml) in the QML harness, with
# sample data on screen, at phone (2.75x and 3x, upright and sideways), tablet and desktop sizes, plus the setup steps.
# Fails if anything spills past the screen edge, is cut off or lies over something else (every ui-walk FAIL), a walk does not finish, or QML throws.
# Needs: python3 with PySide6, xvfb-run. Usage: tests/qml-harness/spills.sh [theme]   (default signal)
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
THEME=${1:-signal}
LOGS=${HARNESS_TMP:-/tmp/qml-harness}/logs
mkdir -p "$LOGS"
walk() {   # name width height scale app-args [run.py args]
  local n=$1 w=$2 h=$3 s=$4 args=$5 bad=0; shift 5
  HARNESS_ARG="$args" HARNESS_TMP="${HARNESS_TMP:-/tmp/qml-harness}/$n" QT_SCALE_FACTOR=$s QT_QPA_PLATFORM=xcb timeout 240 xvfb-run -a -s "-screen 0 2400x2400x24" \
    python3 -I -u "$HERE/run.py" "$REPO/themes/$THEME.json" "$LOGS/$n.png" --w "$w" --h "$h" --wait 230000 "$@" > "$LOGS/$n.log" 2>&1
  # The sample data has no server to look links up on, so those two checks can't pass here.
  grep "ui-walk FAIL" "$LOGS/$n.log" | grep -v "FAIL: author link\|FAIL: place link" | sed 's/^qml: //' > "$LOGS/$n.fails"
  echo "$n (${w}x${h} at ${s}x): $(wc -l < "$LOGS/$n.fails") failures"
  cat "$LOGS/$n.fails"
  if [ -s "$LOGS/$n.fails" ]; then bad=1; fi
  if ! grep -q "ui-walk: done" "$LOGS/$n.log"; then echo "$n: walk did not finish"; tail -20 "$LOGS/$n.log"; bad=1; fi
  if grep -q "Traceback\|ReferenceError" "$LOGS/$n.log"; then echo "$n: errors"; grep -A3 "Traceback\|ReferenceError" "$LOGS/$n.log" | head -20; bad=1; fi
  return $bad
}
# Three at a time: one walk takes about a minute, and under more load the page changes outlast its steps.
fail=0
running=()
start() { walk "$@" & running+=($!); if [ ${#running[@]} -ge 3 ]; then finish; fi; }
finish() { local p; for p in "${running[@]}"; do wait "$p" || fail=1; done; running=(); }
start phone      393 842  2.75 "--ui-test --ui-walk" --mobile
start phone-3x   360 780  3    "--ui-test --ui-walk" --mobile
start phone-sideways 842 393 2.75 "--ui-test --ui-walk" --mobile
start small-sideways 780 360 3 "--ui-test --ui-walk" --mobile
start tablet     700 1000 1    "--ui-test --ui-walk" --mobile
start desktop-narrow 1024 700 1 "--ui-test --ui-walk"
start desktop    1440 900 1    "--ui-test --ui-walk"
start setup-phone 393 842 2.75 "--setup-test --ui-walk" --mobile
start setup-sideways 842 393 2.75 "--setup-test --ui-walk" --mobile
start setup-desktop 1024 700 1 "--setup-test --ui-walk"
finish
exit $fail
