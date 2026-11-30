#!/usr/bin/env bash
# Promo editor: cuts the clips from record.sh into a fast montage with punch-in zooms, xfade
# transitions and kinetic captions, then writes docs/media/promo.mp4 and promo.gif.
# Usage: scripts/promo/edit.sh <footage-dir> [out-dir]   (needs ffmpeg and the Inter font)
set -euo pipefail
IN=$(realpath "$1")
OUT=$(realpath -m "${2:-docs/media}")
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$OUT"
FONT=$(fc-match -f '%{file}' "Inter Display:bold" 2>/dev/null || echo /usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf)
FPS=30; CW=1280; CH=720

# Time of a mark ("<seconds> <label>") in a session's .marks file.
at() { awk -v l="$2" '$2 == l { print $1; exit }' "$IN/$1.marks"; }

# seg <name> <clip> <start> <dur> <zoom-from> <zoom-to> [speed] [caption]
# Cuts a piece of a clip, fits it to the canvas and animates a zoom; caption pops in big.
N=0
seg() {
  local clip=$2 ss=$3 d=$4 z0=$5 z1=$6 sp=${7:-1} cap=${8:-}
  N=$((N + 1))
  local src_d; src_d=$(awk -v d="$d" -v s="$sp" 'BEGIN { print d * s }')
  local vf="setpts=PTS/$sp,fps=$FPS,scale=$CW:$CH:force_original_aspect_ratio=increase,crop=$CW:$CH"
  vf+=",scale=w='trunc($CW*($z0+($z1-$z0)*t/$d)/2)*2':h=-2:eval=frame,crop=$CW:$CH"
  if [ -n "$cap" ]; then
    vf+=",drawtext=fontfile=$FONT:text='$cap':fontcolor=white:fontsize='if(lt(t,0.12),40+t*400,88)'"
    vf+=":x=(w-tw)/2:y=h-th-70:shadowcolor=black@0.6:shadowx=0:shadowy=6:box=1:boxcolor=black@0.35:boxborderw=24"
  fi
  ffmpeg -loglevel error -y -ss "$ss" -t "$src_d" -i "$IN/$clip.mp4" -vf "$vf" -t "$d" -an \
    -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p "$WORK/$(printf %02d $N).mp4"
}

# card <dur> <big text> <small text>: animated gradient title card with the app icon popping in.
LOGO="$WORK/logo.png"
(cd "$HERE" && python3 -c "import sys; from covers import logo; logo(180).save(sys.argv[1])" "$LOGO")
card() {
  N=$((N + 1))
  ffmpeg -loglevel error -y -f lavfi -i "gradients=s=${CW}x${CH}:c0=0x2a1450:c1=0x7c3aed:c2=0xec4899:c3=0x0ea5e9:speed=0.06:d=$1:r=$FPS" \
    -loop 1 -i "$LOGO" -filter_complex \
    "[1:v]format=rgba,scale=w='trunc(180*min(1,0.3+t*5)/2)*2':h=-2:eval=frame[l];[0:v][l]overlay=x=(W-w)/2:y=170-h/2:shortest=1,\
drawtext=fontfile=$FONT:text='$2':fontcolor=white:fontsize='min(130,60+t*600)':x=(w-tw)/2:y=(h-th)/2+50:shadowcolor=black@0.4:shadowy=8,\
drawtext=fontfile=$FONT:text='$3':fontcolor=white@0.9:fontsize=34:x=(w-tw)/2:y=(h/2)+150:alpha='min(1,max(0,(t-0.2)*4))'" \
    -t "$1" -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p "$WORK/$(printf %02d $N).mp4"
}

# phone <clip> <start> <dur> <caption>: phone-layout clip slid in over the gradient, caption on the left.
phone() {
  N=$((N + 1))
  ffmpeg -loglevel error -y -f lavfi -i "gradients=s=${CW}x${CH}:c0=0x1e1b4b:c1=0xbe185d:c2=0x7c3aed:speed=0.08:d=$3:r=$FPS" \
    -ss "$2" -t "$3" -i "$IN/$1.mp4" -filter_complex \
    "[1:v]fps=$FPS,scale=-2:620,pad=iw+20:ih+20:10:10:color=0x0b0b10[p];[0:v][p]overlay=x='W*0.62+max(0,700*(0.25-t))*4':y=(H-h)/2,\
drawtext=fontfile=$FONT:text='$4':fontcolor=white:fontsize='min(84,40+t*400)':x=W*0.08:y=(H-th)/2:shadowcolor=black@0.5:shadowy=6" \
    -t "$3" -an -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p "$WORK/$(printf %02d $N).mp4"
}

source "$HERE/cut.sh"

# Chain every piece with short xfade transitions, cycling through a few styles.
TRANS=(slideleft zoomin circleopen smoothup wiperight slidedown radial smoothleft)
X=0.18
inputs=(); filter=""; prev="0:v"; off=0
files=("$WORK"/*.mp4)
for i in "${!files[@]}"; do inputs+=(-i "${files[$i]}"); done
for i in $(seq 1 $((${#files[@]} - 1))); do
  d=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "${files[$((i - 1))]}")
  off=$(awk -v o="$off" -v d="$d" -v x="$X" 'BEGIN { print o + d - x }')
  filter+="[$prev][$i:v]xfade=transition=${TRANS[$((i % ${#TRANS[@]}))]}:duration=$X:offset=$off[v$i];"
  prev="v$i"
done
ffmpeg -loglevel error -y "${inputs[@]}" -filter_complex "${filter%;}" -map "[$prev]" \
  -c:v libx264 -preset slow -crf 22 -pix_fmt yuv420p -movflags +faststart "$OUT/promo.mp4"
ffmpeg -loglevel error -y -i "$OUT/promo.mp4" -vf "fps=12,scale=720:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=160:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle" \
  "$OUT/promo.gif"
ls -la "$OUT"/promo.*
