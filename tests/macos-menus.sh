#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
xcrun swiftc -parse-as-library macos/Engine.swift macos/Menus.swift tests/macos-menus.swift -o "$temp/menus"
"$temp/menus"
python3 - <<'PY'
import json, pathlib, re
files = list(pathlib.Path("languages").glob("*.json"))
assert len(files) == 4
base = json.loads(pathlib.Path("languages/zh-Hans.json").read_text())
for file in files:
    data = json.loads(file.read_text())
    assert data.keys() == base.keys()
    for k, v in data.items():
        assert v and sorted(re.findall(r'%[0-9]', k)) == sorted(re.findall(r'%[0-9]', v))
    print("PASS", file.stem, len(data), "keys and placeholders")
PY
