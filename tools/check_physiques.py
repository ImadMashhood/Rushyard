"""Check Blender sources and athlete manifests before a South content import.

Run with the same Python as tools/athlete.py. Optional argument selects a
separate export directory for revisions. This check never writes an asset.
"""
import argparse
import json
from pathlib import Path

import bpy
import numpy as np

BASE = Path(__file__).resolve().parents[1]/'art/pro'
MATERIALS = ('Jersey', 'Gold', 'Band', 'Ice', 'Carbon', 'Glove', 'Mask', 'Lens',
             'Shell', 'Pants', 'Skin', 'Boot', 'Sole', 'Buckle', 'Ink')


def check(stem, reference):
    manifest = json.loads(stem.with_suffix('.json').read_text())
    assert list(manifest) == list(reference), f'{stem} joint order'
    for key, bone in reference.items():
        assert manifest[key]['parent'] == bone['parent'], f'{stem} hierarchy {key}'
        assert manifest[key]['xyz_cm'] == bone['xyz_cm'], f'{stem} pivot {key}'
        assert key == 'Base' or manifest[key]['weighted_vertices'] > 0, f'{stem} weights {key}'
    with stem.with_suffix('.fbx').open('rb') as f:
        assert f.read(18) == b'Kaydara FBX Binary', f'{stem} FBX'
    bpy.ops.wm.open_mainfile(filepath=str(stem.with_suffix('.blend')), load_ui=False)
    body = bpy.data.objects['FieldAthlete']
    mesh = body.data
    assert tuple(m.name for m in mesh.materials) == MATERIALS, f'{stem} slots'
    assert list(body.vertex_groups.keys()) == list(reference), f'{stem} skin groups'
    rig = body.find_armature().data
    assert len(rig.bones) == len(reference), f'{stem} armature'
    for name, bone in reference.items():
        joint = rig.bones[name]
        assert np.allclose(joint.head_local, bone['xyz_cm'], atol=.0001), f'{stem} {name}'
    points = np.empty(len(mesh.vertices)*3, dtype='f')
    mesh.vertices.foreach_get('co', points)
    points = points.reshape(-1, 3)
    assert np.isfinite(points).all(), f'{stem} nonfinite geometry'
    # Measure the waist at the shirt seam, excluding the arms outside it.
    x,y,z = points.T
    mid = (abs(z-116)<1) & (abs(y)<25)
    width = np.ptp(y[mid])
    print(f'{stem.name}: {len(mesh.vertices)} vertices, waist width {width:.2f} cm')
    return width


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path, nargs='?', default=BASE/'south')
    args = parser.parse_args()
    reference = json.loads((BASE/'FieldAthletePro.json').read_text())
    if args.folder.name=='impact':
        first=json.loads((args.folder/'FieldAthletePro_0_0.json').read_text())
        assert set(first)-set(reference)=={'PadA','PadB','Faceguard','Visor'}
        for joint in reference:
            for field in ('xyz_cm','parent'):
                assert first[joint][field]==reference[joint][field]
        reference=first
    for team in range(4):
        sizes = [check(args.folder.resolve()/f'FieldAthletePro_{team}_{i}', reference)
                 for i in range(4)]
        assert sizes[1] < sizes[2] < sizes[0] < sizes[3], f'Physiques inconsistent for team {team}'
    print(f'16 meshes, {len(reference)} identical joint pivots and {len(MATERIALS)} slots passed')
