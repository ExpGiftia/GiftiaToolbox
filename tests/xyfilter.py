"""Exercise real x64 VSFilter plugins and encoders, including a timed pixel check."""
import json
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
work = pathlib.Path(tempfile.mkdtemp(prefix="xy-test-", dir=root / "build"))
ff = root / "runtime/9.1/ffmpeg.exe"
if not ff.exists():
    ff = root / "ffmpeg.exe"

def run(*args):
    return subprocess.check_output([ff, "-v", "error", *args], timeout=45)

source = work / "黑色 样本.mp4"
run("-f", "lavfi", "-i", "color=black:s=640x360:r=30:d=1", "-c:v", "libx264", source)
sub = source.with_suffix(".ass")
sub.write_text("""[Script Info]
ScriptType: v4.00+
PlayResX: 640
PlayResY: 360
[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Default,Arial,56,&H00FFFFFF,&H00000000,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,0,0,5,10,10,10,1
[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
Dialogue: 0,0:00:00.20,0:00:00.70,Default,,0,0,0,,Giftia 709
""", encoding="utf-8-sig")
script = work / "source.avs"
code = 'return BlankClip(width=640,height=360,length=30,fps=30,pixel_type="YV12",color=$000000)'
script.write_text(code, encoding="ascii")
jobs = []
for mode in ["crf"] + (["nv7000"] if "--gpu" in sys.argv else []):
    for renderer in ["stable", "classic", "libass", "mod", "vmoe", "vmoeRGB", "ffmpeg"]:
        jobs.append(dict(input=str(source), mode=mode, subRenderer=renderer, subMode="auto"))
for extra in [dict(input=str(script)), dict(input=str(source), avs="paste", script=code)]:
    jobs.append(dict(**extra, subRenderer="mod", subMode="manual", sub=str(sub)))
spec = work / "jobs.json"
spec.write_text(json.dumps(jobs), encoding="utf-8")
print(work, flush=True)
proc = subprocess.run([root / "GiftiaToolbox.exe", "--batch", spec], timeout=240)
lines = (work / "jobs.json.log").read_text(encoding="utf-8")
print(lines)
assert proc.returncode == 0
paths = [s[3:] for s in lines.splitlines() if s.startswith("OK ")]
assert len(paths) == len(jobs)
for job, path in zip(jobs, paths):
    data = run("-i", path, "-pix_fmt", "gray", "-f", "rawvideo", "pipe:1")
    size = 640 * 360
    assert len(data) == size * 30
    for frame in (1, 13, 27):
        lit = sum(x > 155 for x in data[frame * size:(frame + 1) * size])
        assert (lit > 350 if frame == 13 else lit < 10), (job, frame, lit)
print(len(paths), "timed renders passed")
