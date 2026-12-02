#!/usr/bin/env bash
# Promo recorder: runs the app on a virtual X display against the demo server (mock_abs.py),
# drives it with xdotool and records each session with ffmpeg into <out>/<session>.mp4,
# plus a screenshot per step in <out>/shots and step times in <out>/<session>.marks.
# Usage: scripts/promo/record.sh <path-to-tympanicz-binary> [out-dir]
# Needs: Xvfb, xdotool, ffmpeg, python3 with Pillow. Env: SCENES (scene file), SCALE (UI scale),
# CONF_EXTRA (extra lines for the app config of the next session).
set -euo pipefail
APP=$(realpath "$1")
OUT=$(realpath -m "${2:-promo-out}")
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$OUT/shots"
export HOME="$OUT/home" XDG_CONFIG_HOME="$OUT/home/.config" XDG_DATA_HOME="$OUT/home/.local/share"
export DISPLAY=:99 QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=${SCALE:-1.5}   # big UI reads well when scaled down
THEMES="$XDG_DATA_HOME/tympanicz/Tympanicz/themes"
BUILTIN=":/qt/qml/Tympanicz/themes"
PORT=13378

cleanup() { kill $(jobs -p) 2>/dev/null || true; }
trap cleanup EXIT

python3 "$HERE/make_themes.py" "$THEMES"
(cd "$HERE" && python3 mock_abs.py $PORT) &
Xvfb :99 -screen 0 1920x1280x24 -nolisten tcp &
for _ in $(seq 60); do curl -sf --noproxy '*' "http://127.0.0.1:$PORT/api/libraries" > /dev/null && break; sleep 0.5; done

# --- helpers -------------------------------------------------------------------------------
T0=0; SESSION=""; STEP=0
mark() { awk -v n="$(date +%s.%N)" -v t="$T0" -v l="$1" 'BEGIN { printf "%.2f %s\n", n - t, l }' >> "$OUT/$SESSION.marks"; }
shot() { STEP=$((STEP + 1)); ffmpeg -loglevel error -y -f x11grab -draw_mouse 0 -video_size "${W}x${H}" -i :99+0,0 \
           -frames:v 1 "$OUT/shots/$SESSION-$(printf %02d $STEP)-$1.png"; }
click() { xdotool mousemove "$1" "$2"; sleep 0.15; xdotool click 1; }
hover() { xdotool mousemove "$1" "$2"; }
scroll() { local n=$2; xdotool mousemove "$1" 400; for _ in $(seq "$n"); do xdotool click "$3"; sleep 0.06; done; }
pause() { sleep "$1"; }

# start_session <name> <theme-path> <width> <height> [app args...]   (size in screen pixels)
start_session() {
  SESSION=$1; W=$3; H=$4; STEP=0
  rm -f "$OUT/$SESSION.marks"
  mkdir -p "$XDG_CONFIG_HOME/tympanicz"
  cat > "$XDG_CONFIG_HOME/tympanicz/Tympanicz.conf" <<EOF
[abs]
server=http://127.0.0.1:$PORT
username=evelynn
token=demo

[theme]
path=$2

[library]
last=lib-books
${CONF_EXTRA:-}
EOF
  shift 4
  local geo; geo=$(awk -v w="$W" -v h="$H" -v s="$QT_SCALE_FACTOR" 'BEGIN { printf "%dx%d", w / s, h / s }')
  "$APP" -qwindowgeometry "$geo+0+0" "$@" > "$OUT/$SESSION.log" 2>&1 &
  APP_PID=$!
  sleep 4
  # Tokens live in the keychain now, which this headless display lacks: press "Sign in" on the
  # login card (server and user are prefilled; the demo server takes any password).
  click $((W / 2)) "$(awk -v h="$H" -v s="$QT_SCALE_FACTOR" 'BEGIN { printf "%d", h / 2 + 158 * s }')"
  sleep 4   # shelves, covers and palette generation
  ffmpeg -loglevel error -y -f x11grab -draw_mouse 0 -framerate 30 -video_size "${W}x${H}" -i :99+0,0 \
    -c:v libx264 -preset ultrafast -crf 14 -pix_fmt yuv420p "$OUT/$SESSION.mp4" &
  REC_PID=$!
  T0=$(date +%s.%N)
  sleep 0.5
}

end_session() {
  sleep 0.5
  kill -INT $REC_PID; wait $REC_PID || true
  kill $APP_PID; wait $APP_PID 2>/dev/null || true
}

# --- sessions -------------------------------------------------------------------------------
source "$HERE/${SCENES:-scenes.sh}"   # SCENES picks another scene file
echo "done: $OUT"
