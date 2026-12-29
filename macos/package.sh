#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app="${1:-$PWD/build/GiftiaToolbox.app}"
test "$(basename "$app")" = GiftiaToolbox.app
codesign --verify --deep --strict "$app"
version=$(plutil -extract CFBundleShortVersionString raw "$app/Contents/Info.plist")
arch=$(lipo -archs "$app/Contents/MacOS/GiftiaToolbox")
[[ "$arch" == arm64 || "$arch" == x86_64 ]]
for tool in ffmpeg ffprobe; do
    lipo -verify_arch "$arch" "$app/Contents/Helpers/$tool"
done
mkdir -p build
name="GiftiaToolbox-$version-macOS-$arch.dmg"
stage=$(mktemp -d "$PWD/build/dmg.XXXXXX")
cleanup() {
    if mount | grep -Fq " on $stage/verify ("; then hdiutil detach "$stage/verify" || return; fi
    rm -rf "$stage"
}
trap cleanup EXIT
xcrun swift packaging/Background.swift
python3 -m dmgbuild -s packaging/layout.py -D "app=$app" "GiftiaToolbox $version" "$stage/$name"
hdiutil verify "$stage/$name"
hdiutil attach -readonly -nobrowse -mountpoint "$stage/verify" "$stage/$name"
test "$(readlink "$stage/verify/Applications")" = /Applications
codesign --verify --deep --strict "$stage/verify/GiftiaToolbox.app"
diff -qr "$app" "$stage/verify/GiftiaToolbox.app"
hdiutil detach "$stage/verify"
mv "$stage/$name" "build/$name"
cd build
shasum -a 256 "$name" | tee "$name.sha256"
