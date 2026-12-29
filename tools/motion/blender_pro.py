"""Extended deformation stack for the existing FieldAthlete mesh, in centimetres."""
import json
from collections import defaultdict
from mathutils import Vector
import numpy as np


def fit_anatomy(out, bones, vertices, bind, pts, weights, idx, asset="FieldAthletePro"):
    """Keep the old pivots. Add body and glove deformation from the same morphed source."""
    def joint(name, xyz, parent):
        bones[name] = (np.array(xyz) / 100, parent)

    def reparent(name, parent):
        bones[name] = (bones[name][0], parent)

    joint('Pelvis', (0, 0, 102), 'Base')
    joint('Lumbar', (1, 0, 112), 'Pelvis')
    joint('Chest', (1.5, 0, 131), 'Lumbar')
    joint('Neck', (2, 0, 158), 'Chest')
    reparent('Head', 'Neck')
    glove = defaultdict(dict)
    for suffix, prefix, sign in [('A', 'Left', 1), ('B', 'Right', -1)]:
        joint('Clavicle'+suffix, (1.5, 8*sign, 153), 'Chest')
        reparent('Bicep'+suffix, 'Clavicle'+suffix)
        reparent('Thigh'+suffix, 'Pelvis')
        joint('Roll'+suffix, (3.5, 33.9*sign, 107.55), 'Fore'+suffix)
        joint('Hand'+suffix, (6.4, 35*sign, 93), 'Roll'+suffix)
        joint('Toe'+suffix, (15.8, 22*sign, 4.5), 'Shoe'+suffix)
        # The existing skin maps the straight arm down beside the pads. Apply
        # the identical affine transform to each source finger pivot.
        old, new = pts[prefix+'ForeArm'], bones['Fore'+suffix][0]
        a = pts[prefix+'Hand'] - old
        b = bones['Hand'+suffix][0] - new
        rot = np.array(Vector(a).rotation_difference(Vector(b)).to_matrix())

        def pivot(p):
            co = rot @ (p-old) + new
            co += (b - rot @ a) * np.clip((p-old) @ a / (a @ a), 0, 1)
            co[0] = .02 + (co[0]-.02)*1.12
            return co

        for finger in ('Thumb', 'Index', 'Middle', 'Ring', 'Pinky'):
            parent = 'Hand'+suffix
            for i in '123':
                key = prefix+'Hand'+finger+i
                name = finger+i+suffix
                bones[name] = (pivot(pts[key]), parent)
                parent = name
        for key, group in weights.items():
            name = key[10:]
            if not name.startswith(prefix+'Hand'):
                continue
            part = name[len(prefix+'Hand'):] or 'Hand'
            for original, w in group:
                if original in idx:
                    glove[idx[original]][part+suffix] = w

    def smooth(start, end, t):
        q = max(0., min(1., (t-start)/(end-start)))
        return q*q*(3-2*q)

    counts = defaultdict(int)
    for index, (xyz, original) in enumerate(zip(vertices, bind)):
        x,y,z = map(float,xyz)
        hand = glove.get(index,{})
        total = sum(hand.values())
        blends = defaultdict(float)
        for bone, w in original.items():
            if w <= 0:
                continue
            def mix(first, second, alpha):
                blends[first] += w*(1-alpha)
                blends[second] += w*alpha

            side = bone[-1]
            if bone == 'Base':
                # Smooth the belt, shirt and collar as they cross the joints.
                if z < 120:
                    mix('Pelvis', 'Lumbar', smooth(104,120,z))
                elif z < 141:
                    mix('Lumbar', 'Chest', smooth(120,141,z))
                elif z < 156 or abs(y) > 11:
                    mix('Chest', 'Clavicle'+('A' if y>0 else 'B'),
                        .55*smooth(137,157,z)*smooth(11,30,abs(y)))
                else:
                    mix('Chest', 'Neck', smooth(157,164,z))
            elif bone == 'Head':
                mix('Neck', 'Head', smooth(161,167,z))
            elif bone.startswith('Bicep'):
                mix(bone, 'Clavicle'+side, .8*smooth(145,163,z))
            elif bone.startswith('Fore'):
                # The source wrist and phalanx groups share the old Fore
                # influence. Restore the same proportions in the new stack.
                d = min(total,w)
                for k,v in hand.items():
                    blends[k] += d*v/total
                roll = 1-smooth(95,120,z)
                blends['Roll'+side] += (w-d)*roll
                blends[bone] += (w-d)*(1-roll)
            elif bone.startswith('Shoe'):
                mix(bone, 'Toe'+side, smooth(12.8,18.7,x))
            else:
                blends[bone] += w
        top = sorted(((k,v) for k,v in blends.items() if v>.002), key=lambda e:-e[1])[:4]
        if not top:
            raise ValueError(f'Unweighted vertex {index}')
        norm = sum(v for _,v in top)
        bind[index] = {k:v/norm for k,v in top}
        for k,v in top:
            counts[k] += 1
    missing = set(bones) - counts.keys() - {'Base'}
    if missing:
        raise ValueError(f'No vertices on bones {missing}')
    info = {k:dict(parent=parent, xyz_cm=(pt*100).round(4).tolist(),
                   weighted_vertices=counts[k]) for k,(pt,parent) in bones.items()}
    (out/(asset+'.json')).write_text(json.dumps(info,indent=2)+'\n')
