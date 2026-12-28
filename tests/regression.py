"""Queue, conflict, error recovery and duplicate-submission regression tests."""
import json
import pathlib
import subprocess
import tempfile
import time
root=pathlib.Path(__file__).resolve().parents[1]
work=pathlib.Path(tempfile.mkdtemp(prefix="queue-",dir=root/"build"))
app=root/"GiftiaToolbox.exe"
def check(case,expected=0,**config):
    spec=work/(case+".json")
    spec.write_text(json.dumps(config),encoding="utf-8")
    p=subprocess.run([app,"--queue",spec],timeout=90)
    report=pathlib.Path(str(spec)+".log").read_text(encoding="utf-8")
    print(case,report,flush=True)
    assert p.returncode==expected,report
    return report
files=[]
for i in range(3):
    f=work/f"source {i}.mp4"
    subprocess.run([root/"ffmpeg.exe","-loglevel","error","-f","lavfi","-i",f"testsrc2=s=384x216:r=24:d=1,eq=contrast={1+i/10}","-f","lavfi","-i","sine=d=1","-c:v","libx264","-c:a","aac",f],check=True)
    files.append(str(f))
before=[pathlib.Path(f).read_bytes() for f in files]
protected=work/"shared_x264.mp4"
protected.write_bytes(b"existing-output")
report=check("duplicate-and-collision",files=files+[files[0]],name="shared",parallel=3,avs="bridge")
assert "workers=3 jobs=3" in report and report.count("OK ")==3
assert protected.read_bytes()==b"existing-output" and len(list(work.glob("shared*.mp4")))==4
report=check("error",1,files=[files[0]],extra="--not-a-valid-option",name="failed")
assert "ERROR " in report and not list(work.glob("failed*.mp4"))
report=check("retry",files=[files[0]],name="failed")
assert "OK " in report
report=check("missing",1,files=[str(work/"missing.mp4"),files[1]],parallel=1)
assert report.count("ERROR ")==report.count("OK ")==1
report=check("missing-sub",1,files=[files[0]],subMode="manual",sub=str(work/"missing.srt"))
assert "ERROR " in report
report=check("blocked",1,files=[files[0]],out=str(protected))
assert protected.read_bytes()==b"existing-output"
assert not list(work.glob(".xw-*"))
assert all(pathlib.Path(f).read_bytes()==src for f,src in zip(files,before))
print("PASS queue / duplicates / collision / rollback / retry / missing source / bad output / cleanup")


report=check("per-row",files=files,parallel=2,items=[
    dict(mode="crf",crf=19,name="keep",audio="none"),
    dict(mode="abr",rate=1200,name="resize",size="custom",w=320,h=180),
    dict(op="wav",name="sound")])
for name,width,sound in [("keep_x264.mp4",384,False),("resize_x264.mp4",320,True)]:
    p=subprocess.check_output([root/"ffprobe.exe","-v","error","-show_streams","-of","json",work/name])
    streams=json.loads(p)["streams"]
    assert streams[0]["width"]==width
    assert any(st["codec_type"]=="audio" for st in streams)==sound
assert (work/"sound_wav.wav").exists()
print("PASS independent queue settings")
# Simultaneous clients cannot run the same input and encoder.
src=work/"long.mp4"
subprocess.run([root/"ffmpeg.exe","-v","error","-f","lavfi","-i","testsrc2=s=640x360:r=30:d=4","-c:v","libx264","-preset","ultrafast",src],check=True)
clients=[]
for n in range(2):
    spec=work/f"client{n}.json"
    spec.write_text(json.dumps({"files":[str(src)],"threads":2,"name":"protected"}),encoding="utf-8")
    clients.append(subprocess.Popen([app,"--queue",spec]))
assert sorted([c.wait(timeout=90) for c in clients])==[0,1]
assert len(list(work.glob("protected*.mp4")))==1
print("PASS multi-window duplicate lock")
