"""Project editable font outlines onto both sides of the Blender pad geometry."""
from pathlib import Path
from math import *
from fontTools.ttLib import TTFont
from fontTools.pens.basePen import BasePen
import shapely as sh
from shapely import affinity
import re, struct, functools
from kit_numbers import stamp
root=Path(__file__).resolve().parents[1]/'Unreal/Rushyard'
font=TTFont(root/'Content/Data/Anton.ttf')
glyphs=font.getGlyphSet()
names=font.getBestCmap()
class Flat(BasePen):
 def __init__(self):
  super().__init__(glyphs);self.geom=sh.Polygon()
 def _moveTo(self,p):self.loop=[p]
 def _lineTo(self,p):self.loop.append(p)
 def _qCurveToOne(self,a,b):
  p=self.loop[-1]
  for t in [.33,.67,1]:self.loop.append(tuple((1-t)**2*o+2*(1-t)*t*q+t*t*r for o,q,r in zip(p,a,b)))
 def _closePath(self):self.geom=self.geom.symmetric_difference(sh.Polygon(self.loop).buffer(0))
@functools.lru_cache(240)
def letters(msg,height,width):
 x=0;g=[]
 for c in msg:
  k=names.get(ord(c),'space');pen=Flat();glyphs[k].draw(pen);g.append(affinity.translate(pen.geom,x));x+=glyphs[k].width+62
 geom=sh.union_all(g)
 l,b,r,t=geom.bounds
 return affinity.scale(affinity.translate(geom,-(l+r)/2,-b),min(width/(r-l),height/(t-b)*1.09),height/(t-b),origin=(0,0))
@functools.lru_cache(150000)
def project(y,z,side,lift):
 levels=[(118,13.7,16.6),(123.5,14.5,18),(131,15.9,20.2),(138,17.7,22.8),(146,18.3,26),(153,17.5,29.5),(158,15.8,30.5)]
 for (z1,a,b),(z2,c,d) in zip(levels,levels[1:]):
  if z<=z2:break
 f=(z-z1)/(z2-z1);rx=a+(c-a)*f;ry=b+(d-b)*f
 u=-y*side;h=sqrt(1-(u/ry)**2)
 t=atan2(u/ry,side*h);m=z*.01
 ripple=exp(-((m-1.129)/.117)**2)*(.5*sin(142*m+3*cos(4*t)+sin(t))+.3*cos(251*m-3*sin(5*t)))+.25*sin(19*t+7*m)*sin(t)**2
 return (2.4+side*(rx*h+lift+ripple*h),u,z)
@functools.lru_cache(640)
def panel(msg,side,layer,team,as_name=False):
 numbers=msg.isdigit() and not as_name
 patch=stamp(msg,team) if numbers else letters(msg,3.7,26)
 if layer:patch=patch.buffer(.48,quad_segs=2)
 points={};inds=[]
 def add(a,b,c):
  if (b[0]-a[0])*(c[1]-a[1])<(c[0]-a[0])*(b[1]-a[1]):b,c=c,b
  for x,y in [a,b,c]:
   pt=project(x,y+(124.8 if numbers else 149.1),side,.5 if layer else .74)
   inds.append(points.setdefault(pt,len(points)))
 # Slice the glyph to follow the shirt's changing radius.
 l,b,r,t=patch.bounds
 for i in range(floor(l/3),ceil(r/3)):
  piece=patch.intersection(sh.box(i*3,b-1,(i+1)*3,t+1))
  for j in range(floor(b/3),ceil(t/3)):
   strip=piece.intersection(sh.box(l-1,j*3,r+1,(j+1)*3))
   for tri in sh.constrained_delaunay_triangles(strip).geoms:add(*list(tri.exterior.coords)[:3])
 return struct.pack('<iii',side,len(points),len(inds))+b''.join(struct.pack('3f',*p) for p in points)+struct.pack(f'<{len(inds)}i',*inds)

if __name__=='__main__':
 entries=re.findall(r'\{"([^"]+)",(\d+),',(root/'Source/Rushyard/Rosters.h').read_text())
 cities=['HOUSTON','INDIANAPOLIS','JACKSONVILLE','TENNESSEE',
         'BUFFALO','MIAMI','NEW ENGLAND','NEW YORK',
         'BALTIMORE','CINCINNATI','CLEVELAND','PITTSBURGH',
         'DENVER','KANSAS CITY','LAS VEGAS','LOS ANGELES']
 assert len(entries)==10*len(cities)
 (root/'Content/League').mkdir(exist_ok=True)
 # The four base cuts share pad geometry. Keep the legacy atlas for drills.
 for path,start,stop in [('Data/Lettering.bin',0,40),('League/Expansion.bin',40,len(entries))]:
  with (root/'Content'/path).open('wb') as out:
   for i in range(start,stop):
    name,num=entries[i]
    family=name.split(' ',1)[-1].upper().strip()[:13]
    city=cities[i//10]
    parts=b''.join(panel(msg,side,layer,(i//10)%4) for side,label in [(1,city),(-1,family)] for msg,layer in [(num,0),(num,1),(label,0)])
    out.write(struct.pack('i',len(parts))+parts)
