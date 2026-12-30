"""Run in the Unreal editor to create the replaceable masked club decals."""
import unreal as u

directory = '/Game/Yard/Pro'
name = 'M_ClubBadge'
path = directory + '/' + name
lib = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
if lib.does_asset_exist(path):
    material = lib.load_asset(path)
    mel.delete_all_material_expressions(material)
else:
    material = u.AssetToolsHelpers.get_asset_tools().create_asset(
        name, directory, u.Material, u.MaterialFactoryNew())
material.set_editor_property('blend_mode', u.BlendMode.BLEND_MASKED)
material.set_editor_property('two_sided', True)
sample = mel.create_material_expression(material, u.MaterialExpressionTextureSampleParameter2D, -340, 0)
sample.set_editor_property('texture', lib.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
sample.set_editor_property('parameter_name', 'ClubSheet')
mel.connect_material_property(sample, 'RGB', u.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(sample, 'A', u.MaterialProperty.MP_OPACITY_MASK)
lib.save_loaded_asset(material, False)
u.log('Rushyard club decal saved')
