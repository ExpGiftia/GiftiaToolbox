#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bin="${FFMPEG_DIR:-$PWD/macos/build/GiftiaToolbox.app/Contents/Helpers}"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
xcrun swiftc -parse-as-library macos/Engine.swift tests/macos.swift -o "$temp/check"
"$bin/ffmpeg" -v error -f lavfi -i color=black:s=320x180:r=24:d=2 -f lavfi -i anullsrc=r=48000:cl=stereo -shortest -c:v libx264 -c:a aac "$temp/源 片'段.mp4"
"$bin/ffmpeg" -v error -f lavfi -i color=black:s=320x180:r=120:d=1 -c:v libx264 "$temp/120.mp4"
printf '1\n00:00:00,500 --> 00:00:01,500\nGiftia 字幕\n' > "$temp/字 幕'[,].srt"
"$temp/check" "$temp" "$bin"
"$bin/ffmpeg" -v error -i "$temp/源 片'段_x264.mp4" -vf 'select=eq(n\,4)+eq(n\,24)+eq(n\,44),format=gray' -pix_fmt gray -f rawvideo -fps_mode passthrough "$temp/check.raw"
python3 - "$temp/check.raw" <<'PY'
import sys
data = open(sys.argv[1], 'rb').read()
n = 320*180
assert len(data) == n*3
levels = [max(data[i:i+n]) for i in range(0, len(data), n)]
assert levels[0] < 32 and levels[1] > 150 and levels[2] < 32, levels
print('OK · subtitle pixel levels', levels)
PY
