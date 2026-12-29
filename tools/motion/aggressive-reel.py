"""Encode the 30 live UE CatchReview takes. Run from the repository root."""
import json
import re
import subprocess as sp
import sys
from pathlib import Path

root = Path('Builds/OneHit/Linux/Rushyard/Saved/CatchReview')
dest = Path('docs/screenshots/Pro/Catches')
dest.mkdir(parents=True, exist_ok=True)
names = re.findall(r'\{"([^"]+)"', Path('Unreal/Rushyard/Source/Rushyard/AggressiveCatch.h').read_text())
routes = ['Go','Slant','Out','Dig','Post','Corner','Curl','Drag','Quick release','Settled']
takes = re.findall(r'CatchReview clip=(\d+) frame=(\d+) result=(\d+)',Path(sys.argv[1]).read_text())
assert len(names) == len(takes) == 30
font = "Unreal/Rushyard/Content/Data"
parts = []
index = []
offset = 0
for group, (label, file, accent) in enumerate([('LOB','Lobs','ffd140'), ('TOUCH','Touch','61e8f1'), ('BULLET','Bullets','a8fa62')]):
    out = dest / f'Aggressive-{file}.mp4'
    parts.append(out.name)
    frames = []
    filters = ['drawbox=x=26:y=24:w=348:h=77:c=0x08101b@0.90:t=fill',
               f'drawbox=x=26:y=24:w=5:h=77:c=0x{accent}:t=fill']
    for i in range(group * 10, group * 10 + 10):
        idx, contact, result = map(int,takes[i])
        assert idx == i and result == 3 and contact//340 == i
        first = len(frames)
        for frame in range(contact-30,contact+(35 if i in (17,21,25,27) else 48)):
            path = root / f'{frame:05d}.bgra'
            if not path.exists() and len(frames)==first:
                continue
            if not path.exists() or len(frames)==first+60:
                break
            assert path.stat().st_size == 1280*720*4
            frames.append(path)
        assert root / f'{contact:05d}.bgra' in frames and len(frames)-first>=36
        centre = frames.index(root / f'{contact:05d}.bgra') - first
        index.append(dict(name=names[i],path=label,route=routes[i%10],frame=offset+first,
                          touch=offset+first+centre, end=offset+len(frames)))
        print(i+1,names[i],len(frames)-first,'frames',flush=True)
        for text, face, color, size, x, y in [
            (f'{i+1:02}', 'Anton', '0x'+accent, 40, 46, 41),
            (names[i].upper(), 'Anton','white', 23, 110, 37),
            (f'{label}   /   {routes[i%10].upper()}   /   0.5x', 'Barlow','0x'+accent, 15, 111, 72)]:
            filters.append(f"drawtext=fontfile={font}/{face}.ttf:text='{text}':fontcolor={color}:fontsize={size}:x={x}:y={y}:enable='between(n,{first},{len(frames)-1})'")
    offset += len(frames)
    with sp.Popen(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','bgra','-s','1280x720','-r','30',
                   '-i','-','-vf',','.join(filters),'-an','-c:v','libx264','-threads','5','-preset','veryfast',
                   '-crf','19','-pix_fmt','yuv420p','-movflags','+faststart',out],stdin=sp.PIPE) as proc:
        for frame in frames:
            proc.stdin.write(frame.read_bytes())
        proc.stdin.close()
        if proc.wait():
            sys.exit('Encoding failed')
sp.run(['ffmpeg','-v','error','-y','-f','concat','-safe','0','-protocol_whitelist','file,pipe',
        '-i','pipe:0','-c','copy','-movflags','+faststart',dest/'Aggressive30.mp4'],
       input=''.join(f"file 'file:{(dest/part).resolve()}'\n" for part in parts).encode(),check=True)
(dest/'grabs.js').write_text('const grabs = '+json.dumps(index,indent=2)+';\n')
pick = '+'.join("eq(n,"+str(row['touch'])+")" for row in index)
sp.run(['ffmpeg','-v','error','-y','-i',dest/'Aggressive30.mp4',
        '-vf',f"select='{pick}',scale=416:234,tile=3x10",'-frames:v','1','-q:v','2',dest/'Aggressive30.jpg'],check=True)
sp.run(['ffmpeg','-v','error','-y','-i',dest/'Aggressive30.mp4','-vf','scale=854:480',
        '-c:v','libx264','-threads','5','-preset','fast','-crf','23','-pix_fmt','yuv420p',
        '-movflags','+faststart',dest/'Aggressive30-Mobile.mp4'],check=True)
