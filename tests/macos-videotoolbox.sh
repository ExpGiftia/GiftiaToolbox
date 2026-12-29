#!/bin/bash
# Requires a device with H.264 and HEVC Main/Main10 hardware encoding.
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
xcrun swiftc -parse-as-library macos/Engine.swift tests/macos-hardware.swift -o "$temp/check"
"$bin/ffmpeg" -v error -f lavfi -i color=black:s=1920x1080:r=120:d=1 -f lavfi -i anullsrc=r=48000:cl=stereo -shortest -c:v libx264 -preset ultrafast -c:a aac "$temp/源 片.mp4"
printf '1\n00:00:00,250 --> 00:00:00,750\nGiftia 字幕\n' > "$temp/字幕.srt"
"$temp/check" "$temp" "$bin"
for file in "$temp"/源*VT-*; do
  "$bin/ffmpeg" -v error -xerror -i "$file" -f null -
  frames=$("$bin/ffprobe" -v error -count_frames -select_streams v:0 -show_entries stream=nb_read_frames -of csv=p=0 "$file")
  [[ "$frames" = 60 ]]
done
tag=$("$bin/ffprobe" -v error -select_streams v:0 -show_entries stream=codec_tag_string -of csv=p=0 "$temp/源 片_VT-HEVC.mp4")
[[ "$tag" = hvc1 ]]
"$bin/ffmpeg" -v error -i "$temp/源 片_VT-H264.mp4" -vf 'select=eq(n\,5)+eq(n\,30)+eq(n\,55),format=gray' -pix_fmt gray -f rawvideo -fps_mode passthrough "$temp/check.raw"
python3 - "$temp/check.raw" <<'PY'
import sys
data = open(sys.argv[1], 'rb').read()
n = 1280*720
assert len(data) == n*3
levels = [max(data[i:i+n]) for i in range(0, len(data), n)]
assert levels[0] < 32 and levels[1] > 150 and levels[2] < 32, levels
print('PASS 60 frames per output, hvc1, timed hardware subtitles', levels)
PY
