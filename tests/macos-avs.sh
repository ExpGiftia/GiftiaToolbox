#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bin="${FFMPEG_DIR:-$PWD/macos/build/GiftiaToolbox.app/Contents/Helpers}"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
cp tests/packed/*.ass "$temp/"
for type in zlib xz zstd; do
    "$bin/GiftiaAVS" "$bin/VmoePacked.dylib" unpack "$temp/$type.ass" > "$temp/read.ass"
    cmp "$temp/read.ass" "$temp/original.ass"
    echo "PASS $type byte-identical"
done
echo 'BlankClip(width=640,height=360,length=30,fps=30,pixel_type="YV12",color=$000000)' > "$temp/测试.avs"
printf '%s\n' 'Dialogue: 0,0:00:00.20,0:00:00.70,Default,,0,0,0,,{\glass(2)}Test' > "$temp/effects.ass"
xcrun swiftc -parse-as-library macos/Engine.swift tests/macos-avs.swift -o "$temp/test"
"$temp/test" "$temp" "$bin"
"$bin/ffmpeg" -v error -i "$temp/测试_x264.mp4" -vf 'select=eq(n\,1)+eq(n\,13)+eq(n\,27),format=gray' -pix_fmt gray -f rawvideo -fps_mode passthrough "$temp/check.raw"
python3 - "$temp/check.raw" <<'PY'
import sys
data=open(sys.argv[1],"rb").read()
n=640*360
assert len(data)==3*n
levels=[max(data[i:i+n]) for i in range(0,len(data),n)]
assert levels[0]<32 and levels[1]>155 and levels[2]<32,levels
print('PASS native AVS, packed ASS, unsupported effect guard, subtitle timing', levels)
PY
