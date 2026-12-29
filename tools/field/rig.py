"""Bind the reconstructed uniform to the anatomical SOMA joints in Blender."""
import bpy as b, numpy as np, json
from pathlib import Path
from mathutils import Vector
out=Path(__file__).resolve().parents[2]/'art/Field'
b.ops.wm.read_factory_settings(use_empty=True)
scene=b.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
rig=json.loads((out/'rig.json').read_text())
m=np.load(out/'fit.npz')
mesh=b.data.meshes.new('AFD_Uniform')
mesh.from_pydata((100*m['xyz']).tolist(),[],m['tri'].tolist())
mesh.update()
ob=b.data.objects.new('Breakaway',mesh)
scene.collection.objects.link(ob)
for key,color in [('Fabric',(.1,.38,.3)),('Shell',(.02,.15,.10)),('Trim',(.97,.85,.43)),('Shield',(.02,.03,.04)),('Panel',(.03,.20,.14)),('Arms',(.35,.14,.09)),('Cleats',(.9,.86,.79))]:
    mat=b.data.materials.new(key)
    mat.diffuse_color=(*color,1)
    mesh.materials.append(mat)
    if key in ('Fabric','Arms','Cleats'):
        mat.use_nodes=True
        tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
        tex.image=b.data.images.load(str(out/'Tpose.png'),check_existing=True)
        mat.node_tree.links.new(tex.outputs[0],mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
mesh.polygons.foreach_set('material_index',m['kind'].astype(np.int32))
mesh.polygons.foreach_set('use_smooth',np.ones(len(mesh.polygons),bool))
for name in ['uv','uv2']:
    mesh.uv_layers.new(name=name).data.foreach_set('uv',(m[name] if name=='uv2' else m[name][m['tri'].reshape(-1)]).astype(np.float32).ravel())
arm=b.data.armatures.new('SOMA23')
sk=b.data.objects.new('Rig',arm)
scene.collection.objects.link(sk)
b.context.view_layer.objects.active=sk
sk.select_set(True)
b.ops.object.mode_set(mode='EDIT')
for k,(pos,parent) in rig.items():
    bone=arm.edit_bones.new(k)
    bone.head=Vector(pos)*100
    bone.tail=bone.head+Vector((0,0,6))
    if parent:bone.parent=arm.edit_bones[parent]
    group=ob.vertex_groups.new(name=k)
b.ops.object.mode_set(mode='OBJECT')
wt=m['wt']
for i,j in zip(*np.where(wt>.0001)):
    ob.vertex_groups[int(j)].add([int(i)],float(wt[i,j]),'REPLACE')
ob.modifiers.new('SOMA','ARMATURE').object=sk
ob.parent=sk
ob.select_set(True)
b.context.view_layer.objects.active=ob
b.ops.file.pack_all()
b.ops.export_scene.fbx(filepath=str(out/'Field.fbx'),use_selection=True,add_leaf_bones=False,bake_anim=False,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,mesh_smooth_type='FACE')
b.ops.wm.save_as_mainfile(filepath=str(out/'Field.blend'),compress=True)
