"""Import each team/build combination against the original Pro physics skeleton."""
import unreal as u
from pathlib import Path
import runpy

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
root=project.parents[1]
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.EditorAssetLibrary
directory='/Game/Yard/Pro/South'
reference=lib.load_asset('/Game/Yard/Pro/SK_AthletePro')
slots={str(m.material_slot_name) for m in reference.materials}
assert len(slots)==15 and reference.skeleton
for team in range(4):
    for build in range(4):
        key=f'{team}_{build}'
        filename=root/'art/pro/south'/f'FieldAthletePro_{key}.fbx'
        assert filename.exists(),filename
        name='SK_South_'+key
        fbx=u.FbxImportUI()
        for k,v in dict(automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
                        import_as_skeletal=True,import_mesh=True,import_animations=False,import_materials=False,
                        import_textures=False,create_physics_asset=False,skeleton=reference.skeleton).items():
            fbx.set_editor_property(k,v)
        fbx.skeletal_mesh_import_data.set_editor_property('normal_import_method',u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        task=u.AssetImportTask()
        for k,v in dict(filename=str(filename),destination_name=name,destination_path=directory,automated=True,
                        save=True,replace_existing=True,options=fbx).items():
            task.set_editor_property(k,v)
        tools.import_asset_tasks([task])
        assert task.get_editor_property('imported_object_paths'),key
        mesh=lib.load_asset(directory+'/'+name)
        assert mesh and mesh.skeleton==reference.skeleton,key
        assert {str(m.material_slot_name) for m in mesh.materials}==slots,key
        u.log('SOUTH FIT '+key+' '+str(mesh.get_bounds()))
runpy.run_path(str(root/'tools/helmet_import.py'))
u.log('SOUTH IMPORT COMPLETE')
