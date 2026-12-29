"""Draw small filmstrip proofs of the final rig at five poses for each clip."""
from build import *
from PIL import Image, ImageDraw, ImageFont
FONT=ImageFont.truetype('/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf',13) if Path('/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf').exists() else ImageFont.load_default()
def make(group,dest):
    clips=runpy.run_path(str(HERE/'groups'/f'{group}.py'))['CLIPS']
    width=195
    height=139
    for i,(key,c) in enumerate(sorted(clips.items())):
        if i%9==0:
            page=Image.new('RGB',(5*width,9*height),'#0b141c')
            pen=ImageDraw.Draw(page)
        t,tracks,ball=samples(prepare(key,c),key)
        event=np.argmin(abs(t-c['event']))
        for col,f in enumerate([0,event//2,event,(event+len(t)-1)//2,len(t)-1]):
            x0=col*width
            y0=i%9*height
            pts=np.stack([m[1][f] for m in tracks])
            line=pts[:,2,:].mean(0);line[2]=0
            phi=.43
            def project(p):
                a,b,z=(p-line).T
                return np.array([a*np.cos(phi)-b*np.sin(phi),-z+.17*(a*np.sin(phi)+b*np.cos(phi))]).T
            sample=project(pts.reshape(-1,3))
            scale=min(48,87/max(.01,np.abs(sample[:,0]).max()),109/max(.01,-sample[:,1].min()))
            org=[x0+width//2,y0+height-10]
            pen.line((x0,org[1],x0+width-2,org[1]),fill='#283749')
            for j,actor in enumerate(pts):
                xy=project(actor)*scale+org
                color=['#bafa72','#5bb8ff','#ff8972','#ffcd77'][j%4]
                for b in [3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,36,37,38,39,40]:
                    pen.line((*xy[parents[b]],*xy[b]),color,width=5 if b in [11,12,13] else 2)
                x,y=xy[15];r=scale*.115
                pen.ellipse((x-r,y-r,x+r,y+r),fill=color)
            if ball is not None:
                x,y=project(ball[f])*scale+org
                if x0<x<x0+width and y0<y<y0+height:pen.ellipse((x-4,y-2,x+4,y+2),fill='#ff923f')
            pen.text((x0+3,y0+2),f'{key}  {f}' if not col else str(f),fill='#ffb463' if col==2 else '#cadbea',font=FONT)
        if i%9==8 or i==len(clips)-1:page.crop((0,0,5*width,(i%9+1)*height)).save(dest/f'{group}-{i//9}.jpg',quality=92)
if __name__=='__main__':
    import sys
    dest=Path('/tmp/hand-sheets')
    dest.mkdir(exist_ok=True)
    for group in sys.argv[1:]:make(group,dest)
