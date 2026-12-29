"""Fit each badge to the shell with ray casts from both sides."""
import bpy,struct
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.open_mainfile(filepath=str(root/'art/pro/FieldAthlete.blend'))
m=bpy.data.objects['FieldAthlete'].data
bvh=BVHTree.FromPolygons([v.co[:] for v in m.vertices],[p.vertices[:] for p in m.polygons if m.materials[p.material_index].name=='Shell'])
N=22
with (root/'Unreal/Rushyard/Content/Data/Badges.bin').open('wb') as file:
 for idx,(x0,y0,w,h) in enumerate([(14,80,612,498),(625,90,615,498),(0,0,1254,1254),(566,731,680,435)]):
  for side in [-1,1]:
   total=0
   for j in range(N+1):
    for i in range(N+1):
     u=i/N;t=j/N
     x=2+side*(u-.5)*14;z=180.5+(.5-t)*(14*h/w)
     p,n,_,_=bvh.ray_cast(Vector((x,-side*35,z)),Vector((0,side,0)))
     if p is None:p=Vector((x,-side*13,z));n=Vector((0,-side,0));total+=1
     file.write(struct.pack('8f',p.x,-p.y+side*.22,p.z,n.x,-n.y,n.z,(x0+u*w)/1254,(y0+t*h)/1254))
   print(idx,side,'missed',total)
