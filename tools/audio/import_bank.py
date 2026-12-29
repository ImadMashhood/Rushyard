"""Run as a UE 5.9 Python commandlet after mix.py."""
from pathlib import Path
import unreal as ue
folder='/Game/Yard/PlayAudio'
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).parents[1]/'art/Sound/Bank'
jobs=[]
for path in sorted(root.glob('*.wav')):
    job=ue.AssetImportTask()
    for key,value in dict(filename=str(path),destination_path=folder,destination_name=path.stem,automated=True,replace_existing=True,save=True).items():
        job.set_editor_property(key,value)
    jobs.append(job)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(jobs)
assert jobs
for job in jobs:
    name=job.get_editor_property('destination_name')
    wave=ue.EditorAssetLibrary.load_asset(folder+'/'+name)
    assert isinstance(wave,ue.SoundWave),name
    wave.set_editor_property('looping',name in ['Stands','Surge'])
    wave.set_editor_property('compression_quality',85)
    ue.EditorAssetLibrary.save_loaded_asset(wave,False)
ue.log('BANK READY '+str(len(jobs)))
