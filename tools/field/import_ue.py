"""Build a UE skeletal mesh with team-dyeable cloth, skin and molded plastic."""
from pathlib import Path
import unreal as u
data=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).parents[1]/'art/Field'
directory='/Game/Kit'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def load(src,name,opts=None):
 t=u.AssetImportTask()
 for k,x in dict(filename=str(data/src),destination_name=name,destination_path=directory,automated=True,save=True,replace_existing=True).items():t.set_editor_property(k,x)
 if opts:t.set_editor_property('options',opts)
 tools.import_asset_tasks([t])
 u.log('RY IMPORT '+str(t.get_editor_property('imported_object_paths')))
 return lib.load_asset(directory+'/'+name)
fbx=u.FbxImportUI()
fbx.set_editor_property('automated_import_should_detect_type',False)
fbx.set_editor_property('mesh_type_to_import',u.FBXImportType.FBXIT_SKELETAL_MESH)
fbx.set_editor_property('import_as_skeletal',True)
fbx.set_editor_property('import_mesh',True)
fbx.set_editor_property('import_animations',False)
fbx.set_editor_property('import_materials',False)
fbx.set_editor_property('import_textures',False)
fbx.set_editor_property('create_physics_asset',False)
fbx.skeletal_mesh_import_data.set_editor_property('normal_import_method',u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
model=load('Field.fbx','SK_Field',fbx)
u.log('BREAKAWAY '+str(model.get_bounds())+' '+str([str(m.material_slot_name) for m in model.materials]))
image=load('Tpose.png','T_Uniform')
digits=load('Digits.png','T_Number')
mel=u.MaterialEditingLibrary
path=directory+'/M_Dye'
if lib.does_asset_exist(path):
    mat=lib.load_asset(path)
    mel.delete_all_material_expressions(mat)
else:
    mat=tools.create_asset('M_Dye',directory,u.Material,u.MaterialFactoryNew())
def node(kind,x,y,**kwargs):
    obj=mel.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in kwargs.items():obj.set_editor_property(k,v)
    return obj
def link(a,k,b,j):
    assert mel.connect_material_expressions(a,k,b,j),(str(a),k,str(b),j)
def prop(a,k):
    assert mel.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+k))
coord=node('TextureCoordinate',-1400,400,coordinate_index=1,u_tiling=.125,v_tiling=.25)
num=node('VectorParameter',-1370,620,parameter_name='Index',default_value=u.LinearColor(0,0,0,1))
xy=node('ComponentMask',-1180,610,r=True,g=True,b=False,a=False)
link(num,'',xy,'')
plus=node('Add',-950,440)
link(coord,'',plus,'A');link(xy,'',plus,'B')
atlas=node('TextureSample',-680,460,texture=digits)
link(plus,'',atlas,'UVs')
t=node('TextureSample',-1570,-370,texture=image)
# Re-dye just the green textile. Preserve seam shading, gold details, tape and skin.
diff=node('Subtract',-1250,-160)
link(t,'G',diff,'A');link(t,'R',diff,'B')
gain=node('Multiply',-1060,-150,const_b=40.)
link(diff,'',gain,'A')
mask=node('Saturate',-920,-110)
link(gain,'',mask,'')
tint=node('VectorParameter',-1170,-475,parameter_name='Color',default_value=u.LinearColor(.02,1,.5,1))
dye=node('Multiply',-890,-385)
link(tint,'',dye,'A');link(t,'G',dye,'B')
mx=node('LinearInterpolate',-490,-220)
link(t,'RGB',mx,'A');link(dye,'',mx,'B');link(mask,'',mx,'Alpha')
printed=node('LinearInterpolate',-235,-100,const_b=.93)
link(mx,'',printed,'A');link(atlas,'R',printed,'Alpha')
prop(printed,'BASE_COLOR')
prop(node('ScalarParameter',-200,270,parameter_name='Roughness',default_value=.63),'ROUGHNESS')
nm=node('TextureSample',-670,900,texture=lib.load_asset('/Game/Yard/Pro/T_Weave_N'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
link(node('TextureCoordinate',-1070,940,u_tiling=12.,v_tiling=12.),'',nm,'UVs')
prop(nm,'NORMAL')
mat.set_editor_property('used_with_skeletal_mesh',True)
mel.recompile_material(mat)
lib.save_loaded_asset(mat,False)
u.log('BREAKAWAY material ready')
