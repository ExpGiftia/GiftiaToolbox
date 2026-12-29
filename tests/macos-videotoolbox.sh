#!/bin/bash
# Optional device diagnostics. These encoders are not offered by the app.
set -euo pipefail
cd "$(dirname "$0")/.."
bin="${FFMPEG_DIR:-$PWD/macos/build/GiftiaToolbox.app/Contents/Helpers}"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
sysctl -n machdep.cpu.brand_string
for codec in h264 hevc; do
  clip="$temp/$codec.mp4"
  "$bin/ffmpeg" -v error -f lavfi -i testsrc2=s=1280x720:r=30:d=1 \
    -c:v "${codec}_videotoolbox" -allow_sw 0 -b:v 4M "$clip"
  info=$("$bin/ffprobe" -v error -select_streams v:0 -show_entries stream=codec_name,nb_frames -of csv=p=0 "$clip")
  [[ "$info" == "$codec,30" ]]
  "$bin/ffmpeg" -v error -xerror -hwaccel videotoolbox -hwaccel_output_format videotoolbox_vld \
    -i "$clip" -vf hwdownload,format=nv12 -f null -
  echo "$codec · VideoToolbox encode and decode · 30 frames"
done
