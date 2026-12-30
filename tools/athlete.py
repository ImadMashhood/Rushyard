"""Build the playable, fully outfitted AFD South athlete. Blender 4.3."""
from athlete_base import *
import argparse, bpy, math
cli=argparse.ArgumentParser(description=__doc__)
cli.add_argument('--pro',action='store_true')
cli.add_argument('--impact',action='store_true',help='Build the articulated match equipment')
cli.add_argument('--team',type=int,choices=range(4),help='0 Houston, 1 Indianapolis, 2 Jacksonville, 3 Tennessee')
cli.add_argument('--build',type=int,choices=range(4),help='0 field general, 1 speed, 2 explosive, 3 power')
cli.add_argument('--output',type=Path,help='Directory for the Blender, FBX and optional skeleton files')
opts=cli.parse_args()
PRO=opts.pro
team=opts.team
if opts.impact and team is None: cli.error('--impact requires a dressed pro athlete')
if (team is None)!=(opts.build is None) or (team is not None and not PRO):
 cli.error("provide --pro --team N --build N together for the South kit")
asset = "FieldAthletePro" if PRO else "FieldAthlete"
if team is not None:
 from physiques import fit_build, kit_colors
 asset+=f"_{team}_{opts.build}"
from math import sin,cos,pi,exp
from mathutils import Vector,Quaternion
from collections import defaultdict
bpy.ops.wm.read_factory_settings(use_empty=True)
out=root/'art/pro'
dest=(opts.output or (out/'impact' if opts.impact else out/'south' if team is not None else out)).resolve()
dest.mkdir(parents=True,exist_ok=True)
s=bpy.context.scene
s.unit_settings.system='METRIC'
s.unit_settings.scale_length=1
def linear(c):
 return tuple((i/255.)**2.2 for i in bytes.fromhex(c))+(1,)
def material(name,color,rough=.5,metal=0,tex=None,normal=None):
 m=bpy.data.materials.new(name);m.use_nodes=True;m.diffuse_color=linear(color)
 nodes=m.node_tree.nodes;links=m.node_tree.links
 bsdf=nodes.get('Principled BSDF')
 for a,b in [('Base Color',m.diffuse_color),('Roughness',rough),('Metallic',metal)]:bsdf.inputs[a].default_value=b
 if tex:
  img=nodes.new('ShaderNodeTexImage');img.image=bpy.data.images.load(str(out/tex),check_existing=True);links.new(img.outputs[0],bsdf.inputs['Base Color'])
 if normal:
  img=nodes.new('ShaderNodeTexImage');img.image=bpy.data.images.load(str(out/normal),check_existing=True);img.image.colorspace_settings.name='Non-Color'
  n=nodes.new('ShaderNodeNormalMap');n.inputs[0].default_value=.53;links.new(img.outputs[0],n.inputs['Color']);links.new(n.outputs[0],bsdf.inputs['Normal'])
 return m
palette={
 'Jersey':('00573d',.69),'Gold':('ffb51c',.45),'Band':('da221b',.51),'Ice':('ecece2',.59),
 'Carbon':('161920',.54),'Glove':('18222a',.44),'Mask':('262932',.34,.51),
 'Lens':('12212c',.1,.74),'Shell':('004937',.21,.23),'Pants':('152235',.65),
 'Skin':('925032',.44),'Boot':('23272e',.39),'Sole':('f5f5f4',.38),'Buckle':('555b60',.34,.56),'Ink':('090d13',.72)}
if team is not None:
 for slot,color in kit_colors(team).items():palette[slot]=(color,*palette[slot][1:])
materials={k:material(k,*a,tex='skin_male_african_middleage.png' if k=='Skin' else None,normal='weave_gl.jpg' if k in ['Jersey','Pants','Ice','Glove'] else 'skin_male_african_middleage_NRM.png' if k=='Skin' else None) for k,a in palette.items()}
bones={'Base':(np.array([0,0,0.]),None),'Head':(np.array([.025,0,1.63]),'Base'),'Helmet':(np.array([.047,0,1.767]),'Head')}
mapping={}
def rotation(a,b):
 return np.array(Vector(a).rotation_difference(Vector(b)).to_matrix())
for sign,prefix,tag in [(1,'Left','A'),(-1,'Right','B')]:
 arm,elbow,wrist=[pts[prefix+t] for t in ['Arm','ForeArm','Hand']]
 u=np.array([.015,.258*sign,1.518])
 e=np.array([.006,.328*sign,1.221])
 w=np.array([.064,.350*sign,.93])
 bones['Bicep'+tag]=(u,'Base');bones['Fore'+tag]=(e,'Bicep'+tag)
 bones['Thigh'+tag]=(pts[prefix+'UpLeg'],'Base');bones['Shin'+tag]=(pts[prefix+'Leg'],'Thigh'+tag)
 bones['Shoe'+tag]=(pts[prefix+'Foot'],'Shin'+tag)
 for k,old,new,oldend,newend in [('Bicep',arm,u,elbow,e),('Fore',elbow,e,wrist,w)]:
  rot=rotation(oldend-old,newend-new)
  mapping[k+tag]=(v-old)@rot.T+new
  mapping[k+tag]+=(newend-new-rot@(oldend-old))*np.clip((v-old)@(oldend-old)/np.sum((oldend-old)**2),0,1)[:,None]
wg=[defaultdict(float) for _ in v]
for key,arr in weights.items():
 k=key[10:];tag='A' if k.startswith('Left') else 'B';key=k.replace('Left','').replace('Right','')
 name='Base'
 if key=='Head':name='Head'
 if key=='Arm':name='Bicep'+tag
 if key.startswith('Hand') or key=='ForeArm':name='Fore'+tag
 if key in ('Foot','ToeBase'):name='Shoe'+tag
 if key=='UpLeg':name='Thigh'+tag
 if key=='Leg':name='Shin'+tag
 for i,z in arr:wg[i][name]+=z
q=v.copy()
for i in groups['body']:
 norm=sum(wg[i].values())
 for k in wg[i]:wg[i][k]/=norm
 q[i]=sum(mapping.get(k,v)[i]*a for k,a in wg[i].items())
 if v[i,2]<1.085 and abs(v[i,1])<.33:
  q[i,0]=.03+(q[i,0]-.03)*1.16
  if v[i,2]>.6:q[i,1]*=1.065
 if v[i,2]>1.65:q[i,1]*=1.045
 if abs(v[i,1])>.346:
  q[i,0]=.02+(q[i,0]-.02)*1.12
verts=[];polys=[];shaders=[];bind=[];coords=[]
def vertex(x,bone):
 verts.append(tuple(np.asarray(x)*100));bind.append({bone:1} if isinstance(bone,str) else bone);return len(verts)-1
def face(ix,mat,tc=None):
 polys.append(ix);shaders.append(mat)
 if tc is None:tc=[(verts[i][0]/20,verts[i][2]/20) for i in ix]
 coords.extend(tc)
# Only the visible head, neck, arms and continuous fitted lower uniform are exported.
idx={}
for poly in f:
 ii=[i for i,j in poly];x,y,z=v[ii].mean(0);h=q[ii,2].mean()
 if abs(y)>.30 or (abs(y)>.22 and z>1.14):
  if h>1.49:continue
  mat='Skin' if h>.96 else 'Glove'
 elif z>1.55:mat='Skin'
 elif .089<z<(1.065 if team is not None else 1.12):
  mat='Pants' if z>.518 else 'Ice'
 else:continue
 for i in ii:
  if i not in idx:idx[i]=vertex(q[i],wg[i])
 face([idx[i] for i in ii],mat, [uv[j] for i,j in poly] if mat=='Skin' else [(uv[j][0]*9,uv[j][1]*9) for i,j in poly])
def loft(bone,rows,mat,detail=36,adjust=None):
 prev=[]
 for j,(z,rx,ry,cx,cy) in enumerate(rows):
  row=[]
  for i in range(detail):
   t=2*pi*i/detail
   co=(cx+rx*cos(t),cy+ry*sin(t),z)
   if adjust:co=adjust(co,t,j)
   row.append(vertex(co,bone))
  if j:
   for i in range(detail):
    k=(i+1)%detail
    tx=i/detail*6;tx2=(i+1)/detail*6;ty=rows[j-1][0]*5;ty2=z*5
    face([prev[i],prev[k],row[k],row[i]],mat if isinstance(mat,str) else mat[j-1],[(tx,ty),(tx2,ty),(tx2,ty2),(tx,ty2)])
  prev=row
def egg(bone,mat,center,r,n=22):
 x,y,z=center;a,b,c=r
 loft(bone,[(z+c*sin(i*pi/12),a*max(.008,cos(i*pi/12)),b*max(.008,cos(i*pi/12)),x,y) for i in range(-6,7)],mat,n)
def strip(bone,mat,a,b,rx,ry,cx=.02,cy=0):
 loft(bone,[(a,rx*.98,ry*.98,cx,cy),(a+.002,rx,ry,cx,cy),(b-.002,rx,ry,cx,cy),(b,rx*.98,ry*.98,cx,cy)],mat)
# Padded fabric with tension lines sloping into the sides and a dropped V collar.
levels=[(1.046,.144,.174),(1.07,.153,.177),(1.088,.157,.179),(1.13,.146,.167),(1.18,.137,.166),(1.235,.145,.18),(1.31,.159,.202),(1.38,.177,.228),(1.46,.183,.26),(1.53,.175,.295),(1.58,.158,.305),(1.605,.138,.28),(1.631,.110,.167),(1.642,.10,.115)]
def shell(z):
 return np.interp(z,[r[0] for r in levels],[r[1] for r in levels]),np.interp(z,[r[0] for r in levels],[r[2] for r in levels])
def jersey(co,t,j):
 x,y,z=co
 fall=exp(-((z-1.129)/.117)**2)
 ripple=fall*(.0028*sin(142*z+3*cos(4*t)+sin(t))+.0015*cos(251*z-3*sin(5*t)))+.0025*sin(19*t+7*z)*sin(t)**2
 z-=max(0,z-1.536)*.75*max(0,1-abs(sin(t))*2)*max(0,cos(t))
 if team is not None:
  flank=sin(t)**4
  tuck=exp(-((z-1.117)/.079)**2)
  ripple+=.004*tuck*sin(z*175+3*sin(3*t)+.5*team)+flank*(.003*sin(83*z+8*cos(t))*fall-.010*exp(-((z-1.186)/.10)**2))
  ripple+=.013*flank*exp(-((z-1.435)/.072)**2)
 return (x+ripple*cos(t),y+ripple*sin(t),z)
loft('Base',[(z,*shell(z),.024,0) for z in np.linspace(1.046,1.642,90)],'Jersey',80,jersey)
loft('Base',[(z,x,y,.024,0) for z,x,y in [(1.634,.109,.158),(1.641,.105,.129),(1.646,.101,.114),(1.65,.096,.106),(1.65,.073,.077)]],['Ice','Gold','Jersey','Carbon'],72,jersey)
if team is None:
 strip('Base','Pants',.998,1.077,.167,.198)
else:
 # Tuck the waistband under the V-tapered shirt rather than allowing
 # the original cylindrical ring to emerge through a compression fold.
 loft('Base',[(.998,.163,.194,.02,0),(1.007,.167,.198,.02,0),
              (1.041,.166,.196,.02,0),(1.053,.136,.162,.02,0),
              (1.064,.129,.151,.02,0)],'Pants')
strip('Base','Carbon',1.017,1.052,.172,.203)
for i in range(12 if team is None else 0):
 a=i*2*pi/12;egg('Base','Pants',(.02+.173*cos(a),.204*sin(a),1.037),(.012,.012,.03),10)
egg('Base','Buckle',(.198,0,1.038),(.009,.032,.019))
for sign,tag in [(1,'A'),(-1,'B')]:
 arm='Bicep'+tag;fore='Fore'+tag;shin='Shin'+tag;thigh='Thigh'+tag
 # A tight elastic opening below a reinforced, low-profile pad cap.
 layers=[(1.364,.060,.29),(1.37,.086,.295),(1.378,.087,.296),
         (1.382,.091,.296),(1.394,.091,.296),(1.403,.093,.294),
         (1.416,.097,.292),(1.423,.098,.292),(1.435,.101,.289),
         (1.452,.102,.286),(1.457,.101,.283),(1.464,.108,.281),
         (1.48,.112,.278),(1.548,.118,.26),(1.574,.118,.253),
         (1.586,.116,.248),(1.603,.111,.236),(1.615,.102,.216),
         (1.627,.089,.19),(1.635,.068,.165),(1.636,.009,.141)]
 def sleeve(co,t,j):
  x,y,z=co
  tension=exp(-((z-1.454)/.024)**2)
  fold=.0021*tension*sin(z*399+2*cos(3*t))
  return x+fold*cos(t),y+fold*sin(t),z+.011*cos(t)*max(0,1-(z-1.364)*5)
 if team is None:loft(arm,[(z,r,r*.89,.013,y*sign) for z,r,y in layers],
      ['Jersey','Jersey','Gold','Jersey','Band','Ice','Gold']+['Jersey']*(len(layers)-8),52,sleeve)
 loft(fore,[(h,r,r*.89,c,t*sign) for h,r,c,t in [(1.134,.046,.024,.331),(1.139,.063,.024,.331),(1.151,.064,.022,.33),(1.156,.064,.022,.329),(1.193,.065,.021,.327),(1.2,.044,.021,.327)]],['Carbon','Carbon','Gold','Carbon','Carbon'])
 loft(fore,[(h,r,r*.78,c,.35*sign) for h,r,c in [(.916,.032,.076),(.919,.051,.076),(.938,.048,.068),(.949,.046,.067),(.956,.045,.064),(.974,.043,.06),(.98,.042,.057),(.991,.043,.054),(.996,.032,.053)]],['Glove','Glove','Jersey','Ice','Ice','Carbon','Ice','Ice'])
 # Tight knee band and fitted socks. Stripes follow the shin taper.
 if team is None:loft(shin,[(h,r,t,c,a*sign) for h,r,t,c,a in [(.471,.059,.048,.003,.174),(.477,.085,.066,.006,.174),(.496,.086,.066,.007,.173),(.519,.084,.066,.012,.167),(.542,.082,.07,.02,.163),(.547,.06,.05,.02,.161)]],['Pants','Pants','Pants','Pants','Pants'])
 if team is None:loft(shin,[(h,r,r*.91,-.004,a*sign) for h,r,a in [(.308,.054,.206),(.317,.079,.206),(.348,.085,.202),(.356,.086,.2),(.373,.087,.198),(.383,.088,.196),(.404,.089,.194),(.411,.061,.193)]],['Ice','Jersey','Ice','Gold','Ice','Jersey','Ice'])
 if team is None:
  for off,mat,width in [(0,'Gold',.013),(.016,'Ice',.005),(-.016,'Band',.005)]:
   loft(thigh,[(z,width,.008,.024+off,y*sign) for z,y in [(.584,.22),(.66,.217),(.73,.223),(.81,.229),(.89,.224),(.96,.208),(1.01,.197)]],mat,8)
 # Eyes and eye black underneath the dark shield.
 egg('Head','Ice',(.141,.033*sign,1.766),(.012,.016,.011))
 egg('Head','Ink',(.153,.033*sign,1.766),(.004,.006,.007))
 egg('Head','Ink',(.143,.042*sign,1.742),(.006,.021,.004))
# Helmet with separate shell, facemask and reflective shield.
bpy.ops.import_scene.gltf(filepath=str(root/'art/helmet.glb'))
for o in list(bpy.context.scene.objects):
 if o.type!='MESH' or o.name in ('back_soft','Top_soft','Front_soft'):continue
 mat={'main_helmet':'Shell','Top_strip':'Gold','Face_guard_holder':'Ice','Sweep':'Mask'}.get(o.name,'Carbon')
 part='Faceguard' if opts.impact and mat=='Mask' else 'Helmet'
 inds=[vertex((o.matrix_world@a.co+Vector((8,-1,-78)))*.00174+Vector((.048,0,1.761)),part) for a in o.data.vertices]
 for p in o.data.polygons:face([inds[i] for i in p.vertices],mat)
egg('Visor' if opts.impact else 'Helmet','Lens',(.119,0,1.782),(.108,.137,.058),44)
# Keep the continuous skin mesh exposed when the shell separates.
# An additional rigid cap intersects the forehead during head rotation.
if team is None:egg('Helmet','Ice',(.186,0,1.666),(.043,.063,.034))
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete()
bpy.ops.import_scene.gltf(filepath=str(root/'art/player-study/mint/football-cleats.glb'))
o=bpy.context.object
for sign,tag in [(1,'A'),(-1,'B')]:
 inds=[vertex((.085-a.co.y*.163,sign*.219+a.co.x*.157,.095+a.co.z*.118),'Shoe'+tag) for a in o.data.vertices]
 for p in o.data.polygons:
  face([inds[i] for i in p.vertices],'Boot' if p.center.z>-.395 else 'Sole')
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete()
if team is not None:
 from football_kit import dress
 dress(globals(),team)
 from field_gear import equip
 equip(globals(),team,opts.build)
 fit_build(verts,bind,opts.build,team)
 if opts.impact:
  for tag,sign in [('A',1),('B',-1)]:
   bones['Pad'+tag]=(np.array([.015,.258*sign,1.518]),'Clavicle'+tag)
   # The inner layer stays attached to the arm as the outer crown lifts.
   egg('Bicep'+tag,'Carbon',(.013,.271*sign,1.502),(.106,.097,.115),32)
  for k in cap_vertices:
   arm=next(iter(bind[k]))
   z=verts[k][2]
   u=float(np.clip((z-139)/14,0,1))
   w=u*u*(3-2*u)
   bind[k]={arm:1-w,'Pad'+arm[-1]:w}
  bones['Faceguard']=(np.array([.182,0,1.71]),'Helmet')
  bones['Visor']=(np.array([.119,0,1.782]),'Helmet')
if PRO:
 from motion.blender_pro import fit_anatomy
 fit_anatomy(dest,bones,verts,bind,pts,weights,idx,asset)
mesh=bpy.data.meshes.new('AFD_Pro');mesh.from_pydata(verts,[],polys);mesh.update()
ob=bpy.data.objects.new('FieldAthlete',mesh);s.collection.objects.link(ob)
for m in materials.values():ob.data.materials.append(m)
order=list(materials)
for p,name in zip(mesh.polygons,shaders):p.material_index=order.index(name);p.use_smooth=True
mesh.uv_layers.new(name='UVMap').data.foreach_set('uv',np.asarray(coords,dtype=np.float32).ravel())
arm=bpy.data.armatures.new('RushRig');sk=bpy.data.objects.new('Rig',arm);s.collection.objects.link(sk);bpy.context.view_layer.objects.active=sk;sk.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
for name,(pt,parent) in bones.items():
 b=arm.edit_bones.new(name);b.head=Vector(pt*100);b.tail=b.head+Vector((0,0,8))
for name,(_,parent) in bones.items():
 if parent:arm.edit_bones[name].parent=arm.edit_bones[parent]
bpy.ops.object.mode_set(mode='OBJECT')
for k in bones:ob.vertex_groups.new(name=k)
for i,weights_ in enumerate(bind):
 for k,w in weights_.items():
  if w>.001:ob.vertex_groups[k].add([i],w,'REPLACE')
ob.modifiers.new('Athlete skin','ARMATURE').object=sk;ob.parent=sk
bpy.context.view_layer.objects.active=ob;ob.select_set(True)
s.render.engine='CYCLES';s.cycles.samples=6;s.cycles.use_denoising=True
s.unit_settings.scale_length=.01
bpy.ops.file.pack_all()
bpy.ops.export_scene.fbx(filepath=str(dest/(asset+'.fbx')),use_selection=True,add_leaf_bones=False,bake_anim=False,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,mesh_smooth_type='FACE')
bpy.ops.wm.save_as_mainfile(filepath=str(dest/(asset+'.blend')),compress=True)
print('Player',len(verts),len(polys),len(bind),flush=True)
