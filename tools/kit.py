"""Blender 4.3: create an articulated football kit. Forward +X, up +Z. Distances in metres."""
import bpy,math,struct
from pathlib import Path
from math import pi,sin,cos
from mathutils import Vector
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(root/'art/helmet.glb'))
# Material indices are shared by the two renderers.
palette=['005b45','ffb917','101927','faf4e5','854831','23334b','111c2a','aa4a22','be2724']
materials=[]
for i,name in enumerate(['Uniform','Trim','Carbon','White','Skin','Visor','Pants','Pigskin','Piping']):
 m=bpy.data.materials.new(name)
 m.diffuse_color=tuple((v/255)**2.2 for v in bytes.fromhex(palette[i]))+(1,)
 m.metallic=.7 if i==5 else .08
 m.roughness=.14 if i==5 else .45
 materials.append(m)
origins=[(0,0,0),(0,0,1.745),(.0,-.334,1.49),(.0,.334,1.49),(0,-.334,1.155),(0,.334,1.155),(0,-.134,.936),(0,.134,.936),(0,-.134,.51),(0,.134,.51),(0,0,0)]
pieces={}
def add(part,mat,verts,faces):
 v,f=pieces.setdefault((part,mat),([],[]));n=len(v)
 v.extend(verts);f.extend([tuple(vi+n for vi in face) for face in faces])
for o in list(bpy.context.scene.objects):
 if o.type=='MESH':
  mat={'main_helmet':0,'Top_strip':1,'Face_guard_holder':3,'Sweep':2}.get(o.name,2)
  if o.name in ('back_soft','Top_soft','Front_soft'):continue
  vs=[tuple((o.matrix_world@v.co+Vector((8,-1,-78)))*.00194) for v in o.data.vertices]
  add(1,mat,vs,[f.vertices[:] for f in o.data.polygons])
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete()
def rings(part,mat,rows,n=20,x=0,y=0):
 verts=[];faces=[]
 for j,row in enumerate(rows):
  z,a,b,*ofs=row
  for i in range(n):
   theta=2*pi*i/n
   verts.append((x+a*cos(theta)+(ofs[0] if ofs else 0),y+b*sin(theta),z))
   if j:
    k=(j-1)*n+i;l=(j-1)*n+(i+1)%n
    faces.append((k,l,l+n,k+n))
 faces += [tuple(reversed(range(n))),tuple(range(len(verts)-n,len(verts)))]
 add(part,mat,verts,faces)
def egg(part,mat,x,y,z,a,b,c,n=14):
 rings(part,mat,[(z+c*sin(i*pi/12),a*cos(i*pi/12),b*cos(i*pi/12)) for i in range(-6,7)],n,x,y)
def tape(part,mat,l,h,a,b,x=0):
 rings(part,mat,[(l,a,b),(h,a,b)],24,x)
# Tapered mesh jersey with raised hems, broad shoulder yoke and inset waist
rings(0,0,[(.96,.134,.19),(1,.164,.215),(1.05,.157,.215),(1.08,.16,.22),(1.11,.15,.214),(1.24,.167,.245),(1.36,.199,.29),(1.49,.205,.324),(1.58,.179,.343),(1.625,.123,.237),(1.64,.095,.13)],32)
tape(0,1,1.027,1.05,.166,.222)
tape(0,8,1.055,1.075,.165,.22)
egg(0,4,0,0,1.64,.115,.111,.154)
# A separate head stays on the body when the helmet is removed.
rings(0,4,[(1.609,.066,.066,.024),(1.639,.099,.081,.012),(1.69,.107,.096,.002),(1.76,.112,.102,.0),(1.82,.098,.096,-.008),(1.844,.085,.082,-.008)],20)
egg(0,2,-.016,0,1.808,.113,.104,.065,20)
egg(0,4,.107,0,1.706,.019,.018,.024)
egg(0,2,.101,0,1.67,.009,.035,.005)
for sign in [-1,1]:
 egg(0,4,-.012,sign*.095,1.72,.021,.017,.032)
 egg(0,3,.103,sign*.04,1.741,.007,.019,.006)
 egg(0,2,.109,sign*.04,1.741,.005,.006,.006)
 egg(0,2,.103,sign*.041,1.759,.009,.032,.008)
 egg(0,2,.094,sign*.052,1.722,.008,.027,.008)
tape(0,1,1.602,1.633,.145,.15)
tape(0,2,1.63,1.648,.137,.145)
egg(0,6,-.018,0,.966,.158,.222,.145)
tape(0,2,.983,1.019,.17,.227)
egg(0,1,.167,0,1,.012,.048,.019)
# Dark curved shield and chin cup nested inside the imported helmet
egg(1,2,0,0,.004,.156,.144,.155,26)
egg(1,5,.084,0,.032,.108,.15,.067,32)
egg(1,3,.142,0,-.09,.043,.075,.031)
for s in [-1,1]:
 arm=2+int(s>0);fore=arm+2;leg=arm+4;calf=arm+6
 egg(0,0,0,s*.27,1.529,.135,.137,.105)
 egg(arm,4,0,0,-.225,.105,.095,.162)
 egg(arm,4,.042,0,-.217,.074,.078,.122)
 rings(arm,0,[(-.201,.119,.114),(-.16,.128,.126),(-.087,.15,.145),(.01,.165,.169),(.093,.134,.135),(.132,.056,.062)])
 tape(arm,1,-.167,-.14,.135,.134)
 tape(arm,8,-.19,-.169,.129,.126)
 tape(arm,3,-.2,-.192,.125,.12)
 egg(fore,4,0,0,0,.076,.078,.079)
 rings(fore,4,[(-.276,.052,.054),(-.24,.061,.063),(-.111,.086,.078),(-.056,.083,.077),(.017,.069,.07)])
 tape(fore,2,-.09,-.019,.089,.084)
 tape(fore,1,-.061,-.05,.091,.085)
 tape(fore,3,-.282,-.219,.066,.067)
 tape(fore,1,-.268,-.255,.068,.069)
 egg(fore,2,.014,.0,-.324,.069,.063,.083)
 for k in range(4):egg(fore,1,-.026+.026*k,-s*.02,-.376+.009*abs(k-1),.016,.048,.041,10)
 egg(fore,1,.063,-s*.032,-.314,.027,.043,.058,10)
 # compression pants and inset stripes
 rings(leg,6,[(-.451,.084,.079),(-.366,.1,.092),(-.31,.106,.1),(-.204,.129,.111),(-.078,.137,.125),(.03,.127,.11),(.072,.11,.088)])
 egg(leg,1,-.027,s*.108,-.146,.026,.017,.201)
 egg(leg,8,.025,s*.108,-.137,.014,.016,.17)
 egg(leg,6,.046,0,-.397,.082,.098,.093)
 rings(calf,3,[(-.39,.057,.058),(-.267,.064,.065),(-.168,.084,.077,-.015),(-.075,.082,.078),(.0,.076,.075)])
 tape(calf,0,-.216,-.143,.091,.079,-.012)
 tape(calf,1,-.238,-.218,.082,.074,-.008)
 egg(calf,2,0,0,-.378,.09,.077,.084)
 egg(calf,2,.074,0,-.42,.172,.083,.071)
 egg(calf,1,.071,0,-.465,.177,.085,.029)
 for k in range(4):egg(calf,3,.046+k*.025,0,-.351-k*.005,.009,.055,.008,10)
 for k in [-.034,.16,.2]:
  for r in [-1,1]: egg(calf,2,k,r*.044,-.487,.014,.014,.019,8)
egg(10,7,0,0,0,.194,.11,.11,30)
for s in [-1,1]:egg(10,3,s*.111,0,0,.024,.092,.092,20)
for k in range(-3,4):egg(10,3,k*.018,0,.106,.005,.032,.006,10)
out=bytearray()
ball=bytearray()
for (part,mat),(v,f) in sorted(pieces.items()):
 start=len(out)
 mesh=bpy.data.meshes.new('Kit');mesh.from_pydata(v,[],f);mesh.update()
 o=bpy.data.objects.new(f'{part:02d} {materials[mat].name}',mesh);bpy.context.collection.objects.link(o)
 o.location=origins[part];o.data.materials.append(materials[mat])
 if part==10:o.location=(.8,0,.3)
 for p in mesh.polygons:p.use_smooth=True
 mesh.calc_loop_triangles()
 out+=struct.pack('<4I',part,mat,len(mesh.vertices),len(mesh.loop_triangles)*3)
 for vert in mesh.vertices:out+=struct.pack('<6f',*vert.co,*vert.normal)
 for tri in mesh.loop_triangles:out+=struct.pack('<3I',*tri.vertices)
 if part==10:ball.extend(out[start:])
(root/'Unreal/Rushyard/Content/Data/ball.bin').write_bytes(ball)
(root/'Unreal/Rushyard/Content/Data/kit.bin').write_bytes(out)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'art/Rushyard.blend'),compress=True)
# Reduce geometry for the gameplay camera. Keep all articulation pivots intact.
lod=bytearray()
for ob in bpy.context.scene.objects:
 part=int(ob.name[:2]);mat=materials.index(ob.data.materials[0])
 if len(ob.data.polygons)>120:
  dec=ob.modifiers.new("Game LOD","DECIMATE")
  dec.ratio=.12 if part==1 else .32
deps=bpy.context.evaluated_depsgraph_get()
for ob in bpy.context.scene.objects:
 part=int(ob.name[:2]);mat=materials.index(ob.data.materials[0])
 m=ob.evaluated_get(deps).data
 m.calc_loop_triangles()
 lod+=struct.pack('<4I',part,mat,len(m.vertices),len(m.loop_triangles)*3)
 for vert in m.vertices:lod+=struct.pack('<6f',*vert.co,*vert.normal)
 for tri in m.loop_triangles:lod+=struct.pack('<3I',*tri.vertices)
(root/'Unreal/Rushyard/Content/Data/field.bin').write_bytes(lod)
print('LOD',len(lod))
print('parts' ,len(pieces),'bytes',len(out))
