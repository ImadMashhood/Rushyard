"""Encode silent review takes at native speed and half speed from HandRecord captures."""
import subprocess,sys,json
from pathlib import Path
folder=Path(sys.argv[1])
out=Path(__file__).resolve().parents[3]/'AnimationLibrary/hand'
lookup={r['id']:r for r in json.loads((out/'list.json').read_text())}
take=folder.name.split('+')
n=0
filters=['drawbox=x=0:y=0:w=iw:h=64:color=0x08131F@0.94:t=fill','drawbox=x=0:y=650:w=iw:h=70:color=0x08131F@0.96:t=fill']
def title(text,x,y,size,color,when='1'):
    escaped=text.replace("'","")
    filters.append(f"drawtext=fontfile=/usr/share/fonts/google-noto/NotoSans-Bold.ttf:text='{escaped}':x={x}:y={y}:fontsize={size}:fontcolor={color}:enable='{when}'")
title('BREAKAWAY',32,14,28,'0xBafa72')
title('PASS 2     /     HAND-KEYED MOTION     /     UE 5.9',575,19,20,'white')
for i,code in enumerate(take):
    row=lookup[code]
    k=n+row['frames']
    title(code,32,667,26,'0xBafa72',f'between(n,{n},{k-1})')
    title(row['name'],152,665,28,'white',f'between(n,{n},{k-1})')
    n=k
assert n==len(list(folder.glob('Key*.png'))),(n,folder)
for fps,name,speed in [(60,'reel','REAL TIME'),(30,'slow','HALF SPEED')]:
    title(speed,1040,671,20,'0xBafa72')
    subprocess.run(['ffmpeg','-v','error','-y','-framerate',str(fps),'-i',str(folder/'Key%04d.png'),'-vf',','.join(filters),'-an','-c:v','libx264','-threads','4','-crf','17','-pix_fmt','yuv420p','-movflags','+faststart',str(out/(name+'.mp4'))],check=True)
    filters.pop()
