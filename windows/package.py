"""Create a new, self-contained Windows x64 directory. Run after build.ps1."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import os
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
out = root / "build/GiftiaToolbox"
cache = root / "build/dependencies"
packages = {
    "x264": ("https://github.com/Patman86/x264-Mod-by-Patman/releases/download/0.165.3223%2B44/x264-0.165.3223%2B44-518da5b-.Mod-by-Patman.-x64-gcc16.1.0.7z", "844fac678d2adebf7b37cedc7173f40f3cb90fc7ee55d0e1f36be82ee8486743"),
    "x265": ("https://github.com/Patman86/x265-Mod-by-Patman/releases/download/4.3%2B22%2B73/x265-4.3%2B22%2B73-1e85ca6eb-.Mod-by-Patman.-x64-x86-64-gcc16.2.0.7z", "34a7b79df700b76554be3966ffb691c2aaa00482823f7035fd93290159adb9f0"),
    "ffmpeg": ("https://www.gyan.dev/ffmpeg/builds/packages/ffmpeg-9.1-full_build.7z", "1a86f2c8b51b4990ae9a0b0f8bd4f345f5c79389d293ac3fda128a58ec507b16"),
    "media": ("https://mediaarea.net/download/binary/libmediainfo0/26.12/MediaInfo_DLL_26.12_Windows_x64_WithoutInstaller.7z", "29d40204b6092b80b08a13a8b776e81d89f161da55642b7b94d730cc90cba31e"),
    "avs": ("https://github.com/AviSynth/AviSynthPlus/releases/download/v3.7.6/AviSynthPlus_3.7.6_20261025-filesonly.7z", "e7b6273563e10f59857a4085ba0ee7943a639efb73fe3b4ae1ef8c4d19878b9a"),
    "ffms": ("https://github.com/FFMS/ffms2/releases/download/5.0/ffms2-5.0-msvc.7z", "e867a3df7262865107df40f230f5b8e1455905eba9b8852e6f35b1227537caeb"),
    "vmoe": ("https://github.com/computerfan/VSFilterMod/releases/download/r5.3.1-vmod/VSFilterMod_bin_r531_vmod.zip", "01aeb5b9e493a0785fe1c18386212391a04425c4544b4adba68fa42d752546c9"),
    "stable": ("https://github.com/Masaiki/xy-VSFilter/releases/download/20261216/xy-VSFilter_with_libass_20261216.zip", "b95a2ebd7acadef207e21ae17d4a103c747ebdcf4958676d562571935551aabf"),
    "bbedd97": ("https://api.github.com/repos/Masaiki/xy-VSFilter/actions/artifacts/18029444109/zip", "6edebd2df3b00e87a2bfc0aae3316e40594ea6e78bef12e0a2f5189542cc66e4"),
    "seven": ("https://www.7-zip.org/a/7z2501-extra.7z", "cd3cf38085c2cc6839cf72716dafb3175ae425f4fd34faafc6c0b64d618d307f"),
}

def digest(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

def fetch(name):
    url, sha = packages[name]
    archive = cache / (name + ".archive")
    if not archive.exists() or digest(archive) != sha:
        if name == "bbedd97":
            with archive.open("wb") as f:
                subprocess.run(["gh", "api", url], stdout=f, check=True)
        else:
            download(url, archive)
    if digest(archive) != sha:
        raise RuntimeError(f"SHA-256 mismatch for {name}")
    print("Verified", name, flush=True)
    subprocess.run(["7z", "x", "-y", "-o" + str(cache/name), archive], check=True, stdout=subprocess.DEVNULL)

def download(url, file):
    subprocess.run(["curl.exe", "--fail", "-LsS", "--retry", "3", "--retry-all-errors",
                    "--max-time", "360", "--output", file, url], check=True)

def one(folder, file):
    match, = (cache/folder).rglob(file)
    return match

def copy(src, dst):
    target = out / dst
    target.parent.mkdir(parents=True, exist_ok=True)
    if src.is_dir():
        shutil.copytree(src, target)
    else:
        shutil.copy2(src, target)

def main():
    if out.exists():
        raise FileExistsError(f"Choose an empty build tree. Existing output: {out}")
    cache.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(5) as pool:
        list(pool.map(fetch, packages))
    out.mkdir()
    for file in ["GiftiaToolbox.exe", "assets", "platforms/qwindows.dll", "imageformats/qjpeg.dll", "imageformats/qsvg.dll"]:
        copy(root/file, file)
    for module in ["Core", "Gui", "Widgets", "Network", "Svg"]:
        file = "Qt6" + module + ".dll"
        copy(root/file, file)
    msvc = Path(os.environ["ProgramFiles"]) / "Microsoft Visual Studio/2022"
    crt = sorted(msvc.glob("*/VC/Redist/MSVC/14.*/x64/Microsoft.VC*.CRT"))[-1]
    for dll in crt.glob("*.dll"):
        copy(dll, dll.name)
    for bits in (8, 10):
        copy(cache / "x264/x264.exe", f"tools/x264_64-{bits}bit.exe")
        copy(cache / "x265/x265.exe", f"tools/x265_64-{bits}bit[gcc].exe")
    copy(root/"windows/preset.xml", "config/preset.xml")
    copy(cache / "media/MediaInfo.dll", "tools/x64/MediaInfo.dll")
    copy(cache / "media/Developers/License.html", "licenses/MediaInfo.html")
    copy(cache / "seven/x64/7za.exe", "tools/7za.exe")
    copy(cache / "seven/License.txt", "licenses/7-Zip.txt")
    copy(root/"LICENSE", "LICENSE")
    copy(root/"languages", "languages")
    copy(cache/"vmoe/x64/VSFilterMod.dll", "filters/vmoe/VSFilterMod.dll")
    copy(cache/"vmoe/licenses", "licenses/vmoe")
    copy(cache/"vmoe/LICENSE", "licenses/vmoe/LICENSE")
    copy(root/"docs/LICENSE", "licenses/CC-BY-SA-4.0.txt")
    copy(root/"docs/licensing.md", "licenses/Giftia.md")
    for source, expected in {
        "NVEnc/NVEnc_readme.txt": "090e8a995d568bc61c943e549702785b74dd964e9713391b5cbbe38aa7730cc7",
        "NVEnc_license.txt": "a1af95239087bb32fe522c1ba673906733158346ba2f839e598b38468b4df351",
    }.items():
        notice = out/"licenses"/Path(source).name
        download("https://raw.githubusercontent.com/rigaya/NVEnc/9.45/" + source, notice)
        if digest(notice) != expected:
            raise RuntimeError("Unexpected NVEnc notice: " + source)
    for exe in ("ffmpeg.exe", "ffprobe.exe"):
        copy(one("ffmpeg", exe), exe)
    copy(one("ffmpeg", "LICENSE"), "licenses/FFmpeg.txt")
    copy(one("avs", "x64/AviSynth.dll"), "AviSynth.dll")
    copy(one("avs", "avisynthdoc/license.html"), "licenses/AviSynth.html")
    copy(one("ffms", "x64/ffms2.dll"), "ffms2.dll")
    copy(one("ffms", "COPYING.GPLv3"), "licenses/FFMS2.txt")
    for variant in ("stable", "bbedd97"):
        copy(cache/variant/"x64/VSFilter.dll", f"filters/xy/{variant}/VSFilter.dll")
    copy(cache/"bbedd97/x64/licenses", "licenses/xy-development")
    for file in (cache/"stable").iterdir():
        if file.is_file():
            copy(file, "licenses/xy-stable/" + file.name)
    for name in ("GPL-2.0-or-later", "LGPL-3.0-only", "GPL-3.0-only"):
        download(f"https://raw.githubusercontent.com/qt/qtbase/v6.8.3/LICENSES/{name}.txt", out/f"licenses/{name}.txt")
    for name, path in {
        "x264": "Patman86/x264-Mod-by-Patman/0.165.3223%2B44/COPYING",
        "x265": "Patman86/x265-Mod-by-Patman/4.3%2B22%2B73/COPYING",
    }.items():
        download("https://raw.githubusercontent.com/" + path, out/f"licenses/{name}.txt")
    copy(root/"windows/README.txt", "README.txt")
    (out/"licenses/sources.txt").write_text("\n".join(f"{k}  {v[1]}  {v[0]}" for k,v in packages.items()), encoding="utf8")
    files = sorted(f for f in out.rglob("*") if f.is_file())
    (out/"SHA256SUMS.txt").write_text("".join(f"{digest(f)}  {f.relative_to(out)}\n" for f in files), encoding="utf8")

if __name__ == "__main__":
    main()
