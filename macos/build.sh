#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
arch=$(uname -m)
if [[ -n "${FFMPEG_DIR:-}" ]]; then
  bin="$FFMPEG_DIR"
elif [[ "$arch" == arm64 ]]; then
  bin="$PWD/build/ffmpeg-9.0.2-full-macos-arm64"
  archive="$bin.zip"
  if [[ ! -f "$archive" ]]; then
    curl -fLSs --retry 3 -o "$archive.part" "https://github.com/aagedal/ffmpeg-apple-silicon/releases/download/v9.0.2-1/$(basename "$archive")"
    mv "$archive.part" "$archive"
  fi
  echo "004ed3719259c9ce973b82ae399ada187bba62b2eba0c09e7751524b15cbaec3  $archive" | shasum -a 256 -c -
  unzip -oq "$archive" -d build
  for tool in ffmpeg ffprobe; do codesign --verify --strict "$bin/$tool"; done
else
  bin="$(dirname "$(command -v ffmpeg || echo /usr/local/bin/ffmpeg)")"
fi
for tool in ffmpeg ffprobe; do
  [[ -x "$bin/$tool" ]] || { echo "Set FFMPEG_DIR to a directory with ffmpeg and ffprobe"; exit 1; }
  lipo -verify_arch "$arch" "$bin/$tool"
done
encoders=$("$bin/ffmpeg" -hide_banner -encoders)
filters=$("$bin/ffmpeg" -hide_banner -filters)
for enc in libx264 libx265 aac h264_videotoolbox hevc_videotoolbox; do grep -qw "$enc" <<< "$encoders"; done
grep -qw subtitles <<< "$filters" || { echo "FFmpeg needs libass"; exit 1; }
app="$PWD/build/GiftiaToolbox.app"
contents="$app/Contents"
mkdir -p "$contents"/{MacOS,Resources,Helpers}
AVS_WORK="${AVS_WORK:-$PWD/build/mac-avs}"
export AVS_WORK
./avs/build.sh
cp "$AVS_WORK/bundle/"* "$contents/Helpers/"
mkdir -p "$contents/Resources/AVS-Sources" "$contents/Resources/languages"
cp "$AVS_WORK/sources/"* "$contents/Resources/AVS-Sources/"
cp ../languages/*.json "$contents/Resources/languages/"
# Avoid carrying removed translations into incremental builds.
for locale in Localization/*.lproj; do
  rm -rf "$contents/Resources/${locale##*/}"
  cp -R "$locale" "$contents/Resources/"
done
cp Info.plist "$contents/"
cp ../LICENSE "$contents/Resources/Giftia-LICENSE.txt"
cp ../docs/LICENSE "$contents/Resources/CC-BY-SA-4.0.txt"
cp ../docs/licensing.md "$contents/Resources/THIRD-PARTY.md"
cp "$bin/ffmpeg" "$bin/ffprobe" "$contents/Helpers/"
if [[ -f "$bin/LICENSE" && -f "$bin/README.md" ]]; then
  cp "$bin/LICENSE" "$bin/README.md" "$contents/Resources/"
else
  rm -f "$contents/Resources/LICENSE" "$contents/Resources/README.md"
fi
icons=build/Giftia.iconset
mkdir -p "$icons"
sips -s format png -z 1024 1024 ../assets/logo.svg --out build/logo.png >/dev/null
for size in 16 32 128 256 512; do
  sips -z "$size" "$size" build/logo.png --out "$icons/icon_${size}x${size}.png" >/dev/null
  sips -z "$((2*size))" "$((2*size))" build/logo.png --out "$icons/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$contents/Resources/Giftia.icns"
xcrun swiftc -swift-version 5 -target "$arch-apple-macosx14.0" -O -parse-as-library Engine.swift Queue.swift Menus.swift App.swift -o "$contents/MacOS/GiftiaToolbox"
codesign --force -s - "$app"
codesign --verify --deep --strict "$app"
echo "$app"
