"""Encode application-generated BGRA frames. Requires FFmpeg, for previews only."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
out=root/"dist/1.1.0/Preview"
out.mkdir(exist_ok=True,parents=True)
mp4=out/"Snowrest.mp4"
with subprocess.Popen([str(root/".build/showcase.exe")],stdout=subprocess.PIPE,cwd=root) as p:
    subprocess.run(["ffmpeg","-hide_banner","-loglevel","error","-y","-f","rawvideo",
                    "-pix_fmt","bgra","-s","1280x720","-framerate","30","-i","-",
                    "-c:v","libx264","-threads","3","-crf","16","-preset","medium","-pix_fmt",
                    "yuv420p","-movflags","+faststart","-an",str(mp4)],stdin=p.stdout,check=True)
    if p.wait()!=0:raise SystemExit("Demo failed the gesture check")
subprocess.run(["ffmpeg","-hide_banner","-loglevel","error","-y","-ss","16.18","-i",str(mp4),
                "-frames:v","1",str(out/"Broom.png")],check=True)
for t in ("1","4.6","6.2","9.18","12.5","15.77","19.77","21.85"):
    subprocess.run(["ffmpeg","-loglevel","error","-y","-ss",t,"-i",str(mp4),"-frames:v","1",
                     str(root/f".build/demo-{t}.png")],check=True)
