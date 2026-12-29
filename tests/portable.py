"""Verify a fresh Windows distribution with no external codec directory."""
import json
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
ff = root / "ffmpeg.exe"
app = root / "GiftiaToolbox.exe"
work = Path(tempfile.mkdtemp(prefix="独立 测试 ", dir=root / "build"))
source = work / "原片 1.mp4"
poster = work / "图像.png"
spec = work / "test.json"
env = dict(os.environ, PATH=os.environ["SystemRoot"] + r"\System32")
env.pop("QT_PLUGIN_PATH", None)

def run(*args):
    return subprocess.check_output(args, cwd=work, env=env, timeout=100)

run(ff, "-v", "error", "-f", "lavfi", "-i", "color=c=black:s=320x180:r=30:d=1",
    "-f", "lavfi", "-i", "anullsrc=r=48000:cl=stereo:d=1", "-c:v", "libx264", "-c:a", "aac", source)
run(ff, "-v", "error", "-i", source, "-frames:v", "1", "-update", "1", poster)
sub = work / "原片 1.chs.srt"
sub.write_text("1\n00:00:00,200 --> 00:00:00,700\nGiftia\n", encoding="utf-8")
jobs = [
    dict(mode="crf", subMode="auto"), dict(mode="custom"), dict(op="video"),
    dict(op="mux", external=str(source)), dict(op="audio"), dict(op="mp3"),
    dict(op="trim", start=0, end=0.5), dict(op="gif"), dict(op="frame", start=0.1),
    dict(op="poster", poster=str(poster)), dict(op="black"),
]
spec.write_text(json.dumps([dict(input=str(source), name=f"check{i}", **job)
                            for i, job in enumerate(jobs)]), encoding="utf8")
result = subprocess.run([app, "--batch", spec], cwd=work, env=env, timeout=150)
report = spec.with_suffix(".json.log").read_text(encoding="utf8")
print(report, flush=True)
assert result.returncode == 0
files = [Path(s[3:]) for s in report.splitlines() if s.startswith("OK ")]
assert len(files) == len(jobs)
for job, file in zip(jobs, files):
    streams = json.loads(run(root / "ffprobe.exe", "-v", "error", "-of", "json", "-show_streams", file))["streams"]
    kinds = {s["codec_type"] for s in streams}
    expected = {"audio", "video"}
    if job.get("op") in {"audio", "mp3"}:
        expected = {"audio"}
    elif job.get("op") in {"video", "gif", "frame"}:
        expected = {"video"}
    assert kinds == expected, (job, kinds)
    run(ff, "-v", "error", "-xerror", "-i", file, "-f", "null", "-")
pixels = run(ff, "-v", "error", "-i", files[0], "-pix_fmt", "gray", "-f", "rawvideo", "pipe:1")
size = 320 * 180
assert len(pixels) == size * 30
levels = [max(pixels[n*size:(n+1)*size]) for n in (1, 15, 28)]
assert levels[0] < 30 and levels[1] > 155 and levels[2] < 30, levels
assert not list(work.glob(".xw-*"))
print("PASS portable PATH, Chinese paths, timed SRT and FFmpeg tools:", len(files), levels)

# Exercise the exact NVEncC command builder without pretending a GPU ran the plan.
def preview(should_work=True, **options):
    entry = dict(input=str(source), preview=True) | options
    spec.write_text(json.dumps([entry]), encoding="utf8")
    result = subprocess.run([app, "--batch", spec], cwd=work, env=env, timeout=30)
    text = spec.with_suffix(".json.log").read_text(encoding="utf8")
    assert result.returncode == (0 if should_work else 1), text
    return text

assert not (root / "NVEnc").exists()
missing = preview(False, mode="nv7000", preview=False)
assert "https://github.com/rigaya/NVEnc/releases/tag/9.45" in missing and "NVEncC64.exe" in missing
print("PASS missing NVEncC provides official download and installation path")
for mode, rate in [("nv7000", 7000), ("nv10000", 10000), ("nvBili", 6000)]:
    text = preview(mode=mode)
    for token in ("--preset P7", "--tune hq", "--multipass 2pass-full", "--lookahead 32",
                  "--aq-temporal", "--vbr " + str(rate)):
        assert token in text, text
fast = preview(mode="nvFast")
assert "--preset P1" in fast and "--avhw" in fast and "--y4m" not in fast
for option in [dict(subMode="auto"), dict(size="720"), dict(avs="bridge")]:
    text = preview(mode="nvFast", **option)
    assert "--y4m" in text and "--avhw" not in text, text
raw = preview(mode="nv7000", rawNv=True, gpuExtra="--codec hevc --audio-copy")
assert "--codec hevc --audio-copy" in raw and "--preset P7" not in raw and "[封装" not in raw
index = source.with_suffix(".idx")
index.touch()
assert ".sub" in preview(False, subRenderer="vob", subMode="auto")
index.with_suffix(".sub").touch()
dvd = preview(subRenderer="vob", subMode="auto")
assert "VobSub(last" in dvd and "captions.idx" in dvd
print("PASS NVEnc presets, AVS/filter pipes, native options and DVD pair checks (plans only)")
