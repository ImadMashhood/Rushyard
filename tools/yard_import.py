"""Import original textures & effects in an Unreal Editor Python commandlet."""
import unreal as u
from pathlib import Path
data = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir())) / 'Data'
tools = u.AssetToolsHelpers.get_asset_tools()
folder = '/Game/Yard'
lib = u.EditorAssetLibrary
def import_asset(src, dest):
    task = u.AssetImportTask()
    for key, val in dict(filename=str(data / src), destination_path=folder, destination_name=dest, automated=True, replace_existing=True, save=True).items():
        task.set_editor_property(key, val)
    tools.import_asset_tasks([task])
    return lib.load_asset(folder+'/'+dest)
for src, name in [('hit','Hit'),('catch','Grab'),('crowd','Crowd')]:
    wave=import_asset(src+'.wav',name)
    if name=='Crowd':
        wave.set_editor_property('looping',True)
        lib.save_loaded_asset(wave)
tex=import_asset('Turf.png','Grass')
mel=u.MaterialEditingLibrary
for name in ['M_Turf','M_Lamp','M_Kit']:
    path=folder+'/'+name
    if lib.does_asset_exist(path):
        mat=lib.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    def node(kind,x,y):
        return mel.create_material_expression(mat,kind,x,y)
    tint=node(u.MaterialExpressionVectorParameter,-700,0)
    tint.set_editor_property('parameter_name','Color')
    tint.set_editor_property('default_value',u.LinearColor(1,1,1,1))
    output=tint
    if name=='M_Turf':
        sample=node(u.MaterialExpressionTextureSample,-700,-350)
        sample.set_editor_property('texture',tex)
        output=node(u.MaterialExpressionMultiply,-390,-100)
        mel.connect_material_expressions(sample,'RGB',output,'A')
        mel.connect_material_expressions(tint,'',output,'B')
    if name!='M_Lamp':
        mel.connect_material_property(output,'',u.MaterialProperty.MP_BASE_COLOR)
        rough=node(u.MaterialExpressionConstant,-190,230)
        rough.set_editor_property('r',.85 if name=='M_Turf' else .54)
        mel.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
        ambient=node(u.MaterialExpressionMultiply,-190,-300)
        ambient.set_editor_property('const_b',.21)
        mel.connect_material_expressions(output,'',ambient,'A')
        output=ambient
    else:
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    mel.connect_material_property(output,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    if name!="M_Turf":
        mat.set_editor_property("used_with_instanced_static_meshes",True)
    lib.save_loaded_asset(mat,False)
u.log('YARD IMPORT COMPLETE')
