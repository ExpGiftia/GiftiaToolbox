"""Generated fixtures for MediaInfo, CFR, interlace and bit-depth checks."""
from pathlib import Path
import tempfile, json, subprocess, sys
from fractions import Fraction
root=Path(__file__).resolve().parents[1]
work=Path(tempfile.mkdtemp(prefix="media-",dir=root/"build"))
app=root/"GiftiaToolbox.exe"
def fixture(name,filt,pix="yuv420p",flags=()):
    path=work/(name+".mp4")
    subprocess.run([root/"ffmpeg.exe","-v","error","-f","lavfi","-i","testsrc2=s=384x216:r=60:d=2",
        "-f","lavfi","-i","sine=d=2","-vf",filt,"-fps_mode","vfr","-pix_fmt",pix,"-c:v","libx264",
        "-colorspace","bt709","-color_trc","bt709","-color_primaries","bt709","-color_range","tv",
        *flags,"-c:a","aac",path],check=True)
    return path
def info(f):
    return json.loads(subprocess.check_output([app,"--media-info",f],timeout=25))
def probe(f):
    return json.loads(subprocess.check_output([root/"ffprobe.exe","-v","error","-of","json","-show_streams",f]))["streams"][0]
vfr=fixture("vfr","select='if(lt(t,1),not(mod(n,2)),1)'")
ten=fixture("ten","fps=30","yuv420p10le")
tff=fixture("interlaced","tinterlace=mode=interleave_top",flags=["-flags","+ilme+ildct","-x264-params","tff=1"])
v=info(vfr)
print(work)
assert v["FrameRate_Mode"]=="VFR" and "音画不同步" in v["note"] and "Frame rate mode" in v["raw"]
assert v["color_space"]=="bt709"
assert info(ten)["BitDepth"]=="10"
assert info(tff)["field_order"]=="tt" and "隔行" in info(tff)["note"]
tasks=[dict(input=str(vfr),preCfr=True,cfrRate="60"),dict(input=str(ten),avs="bridge",depth=10,cpu="x264_64-10bit.exe"),
       dict(input=str(tff),scan="deint",interlaced=True,name="progressive"),
       dict(input=str(tff),scan="keep",interlaced=True,name="crt")]
if "--portable" in sys.argv:
    tasks.append(dict(input=str(ten), mode="x265", hevc="x265_64-10bit[gcc].exe", name="hevc10"))
elif (root/"encoders/Patman/x264.exe").exists():
    tasks.extend([dict(input=str(ten),cpu=f"x264_Patman64-{n}bit.exe",name=f"pat{n}",mode="crf") for n in [8,10]])
spec=work/"jobs.json"
spec.write_text(json.dumps(tasks))
p=subprocess.run([app,"--batch",spec],timeout=120)
report=Path(str(spec)+".log").read_text(encoding="utf-8")
print(report)
assert p.returncode==0
outputs=[Path(s[3:]) for s in report.splitlines() if s.startswith("OK ")]
assert len(outputs)==len(tasks)
vs=[probe(f) for f in outputs]
print([(v.get("field_order", "unspecified"),v["pix_fmt"],v["avg_frame_rate"]) for v in vs])
assert Fraction(vs[0]["avg_frame_rate"])==60
assert vs[1]["pix_fmt"]=="yuv420p10le"
assert vs[2]["field_order"]=="progressive" and vs[3]["field_order"]=="tt"
if "--portable" in sys.argv:
    assert vs[4]["codec_name"] == "hevc" and vs[4]["pix_fmt"] == "yuv420p10le"
elif len(vs)>4:
    assert vs[4]["pix_fmt"]=="yuv420p" and vs[5]["pix_fmt"]=="yuv420p10le"
print("PASS MediaInfo + CFR + scan + depth")
