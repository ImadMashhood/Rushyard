import bpy,math
from pathlib import Path
from mathutils import Vector,Quaternion
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.open_mainfile(filepath=str(root/'art/pro/FieldAthlete.blend'))
s=bpy.context.scene;rig=bpy.data.objects['Rig'];player=bpy.data.objects['FieldAthlete']
rig.location.y=-46
for name,angle in [('ForeA',-46),('ForeB',-28),('BicepA',20),('BicepB',8),('ThighA',-14),('ShinA',17),('Head',-6)]:
 b=rig.pose.bones[name];b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion((0,0,1),math.radians(angle))
other=rig.copy();s.collection.objects.link(other);other.location.y=48;other.rotation_euler.z=2.75
ob=player.copy();s.collection.objects.link(ob);ob.parent=other;ob.modifiers[0].object=other
s.world=bpy.data.worlds.new('Arena');s.world.color=(.013,.021,.034)
bpy.ops.mesh.primitive_plane_add(size=35000,location=(0,0,0))
m=bpy.data.materials.new('Floor');m.diffuse_color=(.012,.024,.042,1);bpy.context.object.data.materials.append(m)
for loc,power,col in [((256,-210,298),1550000,(1,.85,.7)),((-122,197,236),3800000,(.62,.78,1)),((214,170,110),720000,(.8,.87,1)),((-185,-163,153),2700000,(.65,1,1))]:
 bpy.ops.object.light_add(type='AREA',location=loc);l=bpy.context.object;l.rotation_euler=(Vector((0,0,118))-Vector(loc)).to_track_quat('-Z','Y').to_euler();l.data.energy=power;l.data.color=col;l.data.shape='DISK';l.data.size=160
bpy.ops.object.camera_add(location=(483,-65,115));c=bpy.context.object;c.rotation_euler=(Vector((0,0,97))-c.location).to_track_quat('-Z','Y').to_euler();c.data.lens=74;s.camera=c
s.render.resolution_x=940;s.render.resolution_y=940;s.render.filepath='/tmp/ryhero.png';s.cycles.samples=5;s.view_settings.view_transform='AgX';bpy.ops.render.render(write_still=True)
