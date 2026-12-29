"""Run a local smoke matrix on generated media. Requires the original tool pack."""
import json, pathlib, subprocess, tempfile, sys
from fractions import Fraction
root=pathlib.Path(__file__).resolve().parents[1]
work=pathlib.Path(tempfile.mkdtemp(prefix="giftia-",dir=root/"build"))
def run(program,*args):
    return subprocess.run([root/program,*args],capture_output=True,check=True,timeout=180)
def sample(rate,w=480,h=270):
    name=work/f"测试 空格 {rate}-{w}.mp4"
    run("ffmpeg.exe","-v","error","-f","lavfi","-i",f"testsrc2=size={w}x{h}:rate={rate}","-f","lavfi","-i","sine=frequency=450","-t","0.45","-c:v","libx264","-preset","ultrafast","-c:a","aac",name)
    return str(name)
s=sample(30)
sub=work/"标点 [a],测试.srt"
sub.write_text("1\n00:00:00,000 --> 00:00:01,000\nGiftia 字幕\n",encoding="utf-8")
pr=work/"标记.avi"
run("ffmpeg.exe","-v","error","-i",s,"-pix_fmt","bgra","-c:v","rawvideo","-c:a","pcm_s16le",pr)
jobs=[]
def add(input=s,**opts):
    jobs.append(dict(input=str(input),**opts))
variants = ["x264_64-10bit.exe"]
if "--portable" not in sys.argv:
    variants += ["x264_32-8bit.exe", "x264_32-10bit.exe"]
add(also=variants)
add(mode="abr",avs="bridge",subMode="manual",sub=str(sub))
if "--portable" not in sys.argv:
    add(mode="crf",avs="bridge",avsSource="lw")
add(mode="x265",avs="bridge")
add(pr,avs="pr")
add(mode="bili")
add(sample(60),mode="bili")
add(sample(120),mode="bili")
uhd=sample(30,3840,2160)
add(uhd,mode="uhd")
add(op="wav")
add(op="remux",container="mkv")
add(mode="custom",custom="--crf 20 --preset fast",audio="none")
if "--gpu" in sys.argv:
    add(mode="nv7000",avs="bridge",subMode="manual",sub=str(sub))
    add(mode="nv10000")
    add(pr,mode="nv7000",avs="pr")
    add(mode="nvBili")
    add(uhd,mode="nvFast")
    add(mode="nv7000",rawNv=True,gpuExtra="--codec hevc --preset P5 --vbr 9000 --audio-copy --vpp-unsharp")
spec=work/"matrix.json"
spec.write_text(json.dumps(jobs,ensure_ascii=False),encoding="utf-8")
print(work,flush=True)
p=subprocess.run([root/"GiftiaToolbox.exe","--batch",spec],timeout=300)
report=(work/"matrix.json.log").read_text(encoding="utf-8")
print(report,flush=True)
assert p.returncode==0
outputs=[pathlib.Path(s[3:]) for s in report.splitlines() if s.startswith("OK ")]
assert len(outputs)==len(jobs)+len(variants)
for file in outputs:
    info=json.loads(run("ffprobe.exe","-v","error","-of","json","-show_streams",file).stdout)
    streams=info["streams"]
    if file.suffix==".wav":
        assert streams[0]["codec_type"]=="audio"
        continue
    v=streams[0]
    if "x265" in file.name: assert v["codec_name"]=="hevc"
    if "Bili" in file.name:
        assert (v["width"],v["height"])==(1920,1080)
        assert Fraction(v["avg_frame_rate"])==(30 if " 30-" in file.name else 60)
    if "标记" in file.name:
        assert all(v[k]=="bt709" for k in ["color_space","color_transfer","color_primaries"])
        assert v["color_range"]=="tv" and any(st["codec_type"]=="audio" for st in streams)
    if "3840" in file.name:assert v["width"]==3840
    run("ffmpeg.exe","-v","error","-xerror","-i",file,"-f","null","-")
print("Passed:",len(outputs))
