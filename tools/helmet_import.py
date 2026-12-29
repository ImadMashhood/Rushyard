"""Masked team badges for the shell. Keep original alpha and atlas UVs."""
from pathlib import Path
import unreal as u
data=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))/'Data'
directory='/Game/Yard/Pro'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
mel=u.MaterialEditingLibrary
for file,team in [('crests','League'),('cougars','Jax')]:
 name='T_'+team
 t=u.AssetImportTask()
 for key,value in dict(filename=str(data/(file+'.png')),destination_name=name,destination_path=directory,automated=True,replace_existing=True,save=True).items():
  t.set_editor_property(key,value)
 tools.import_asset_tasks([t])
 tex=lib.load_asset(directory+'/'+name)
 name='M_Badge'+team
 path=directory+'/'+name
 if lib.does_asset_exist(path):
  m=lib.load_asset(path)
  mel.delete_all_material_expressions(m)
 else:
  m=tools.create_asset(name,directory,u.Material,u.MaterialFactoryNew())
 m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
 m.set_editor_property('two_sided',True)
 node=mel.create_material_expression(m,u.MaterialExpressionTextureSample,-330,0)
 node.set_editor_property('texture',tex)
 mel.connect_material_property(node,'RGB',u.MaterialProperty.MP_BASE_COLOR)
 mel.connect_material_property(node,'A',u.MaterialProperty.MP_OPACITY_MASK)
 lib.save_loaded_asset(m,False)
u.log('RY BADGES READY')
