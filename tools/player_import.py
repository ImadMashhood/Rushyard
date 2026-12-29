"""Build a UE skeletal mesh with team-dyeable cloth, skin and molded plastic."""
from pathlib import Path
import unreal as u
data=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).parents[1]/'art/pro'
directory='/Game/Yard/Pro'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def load(src,name,opts=None):
 t=u.AssetImportTask()
 for k,x in dict(filename=str(data/src),destination_name=name,destination_path=directory,automated=True,save=True,replace_existing=True).items():t.set_editor_property(k,x)
 if opts:t.set_editor_property('options',opts)
 tools.import_asset_tasks([t])
 u.log('RY IMPORT '+str(t.get_editor_property('imported_object_paths')))
 return lib.load_asset(directory+'/'+name)
pro = '-YardPro' in u.SystemLibrary.get_command_line()
if not pro:
 hdr=load('stadium_01.hdr','T_StadiumLight')
 u.log('RY LIGHT '+str(hdr.get_class()))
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
model=load('FieldAthletePro.fbx' if pro else 'FieldAthlete.fbx', 'SK_AthletePro' if pro else 'SK_Athlete',fbx)
u.log('RY BOUNDS '+str(model.get_bounds()))
u.log('RY SLOTS '+str([str(m.material_slot_name) for m in model.materials]))
if not pro:
 mel=u.MaterialEditingLibrary
 skin=load('skin_male_african_middleage.png','T_Complexion')
 def normal(filename,dest,flip=False):
  tex=load(filename,dest)
  tex.set_editor_property("srgb",False)
  tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
  tex.set_editor_property('flip_green_channel',flip)
  lib.save_loaded_asset(tex,False)
  return tex
 weave=normal('weave_dx.jpg','T_Weave_N')
 skin_normal=normal('skin_male_african_middleage_NRM.png','T_Complexion_N',True)
 for name,norm in [('M_Textile',weave),('M_Armor',None),('M_Skin',skin_normal)]:
  path=directory+'/'+name
  if lib.does_asset_exist(path):
   mat=lib.load_asset(path)
   mel.delete_all_material_expressions(mat)
  else:
   mat=tools.create_asset(name,directory,u.Material,u.MaterialFactoryNew())
  def node(kind,x,y):
   return mel.create_material_expression(mat,kind,x,y)
  def param(key,value,y):
   n=node(u.MaterialExpressionScalarParameter,-300,y)
   n.set_editor_property('parameter_name',key)
   n.set_editor_property('default_value',value)
   return n
  tint=node(u.MaterialExpressionVectorParameter,-830,0)
  tint.set_editor_property('parameter_name','Color')
  tint.set_editor_property('default_value',u.LinearColor(1,1,1,1))
  base=tint
  if name=='M_Skin':
   sample=node(u.MaterialExpressionTextureSample,-830,-350)
   sample.set_editor_property('texture',skin)
   base=node(u.MaterialExpressionMultiply,-560,-60)
   mel.connect_material_expressions(sample,'RGB',base,'A')
   mel.connect_material_expressions(tint,'',base,'B')
  if norm:
   n=node(u.MaterialExpressionTextureSample,-330,510)
   n.set_editor_property('texture',norm)
   n.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
   mel.connect_material_property(n,'RGB',u.MaterialProperty.MP_NORMAL)
  mel.connect_material_property(base,'',u.MaterialProperty.MP_BASE_COLOR)
  mel.connect_material_property(param('Roughness',.62,190),'',u.MaterialProperty.MP_ROUGHNESS)
  mel.connect_material_property(param('Metallic',0,350),'',u.MaterialProperty.MP_METALLIC)
  bounce=node(u.MaterialExpressionMultiply,-270,-270)
  bounce.set_editor_property('const_b',.115)
  mel.connect_material_expressions(base,'',bounce,'A')
  mel.connect_material_property(bounce,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
  mat.set_editor_property('used_with_skeletal_mesh',True)
  lib.save_loaded_asset(mat,False)
 u.log('RY ATHLETE READY')
else:
 u.log('RY PRO READY')
