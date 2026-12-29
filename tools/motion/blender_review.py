"""Bake one in-place sprint cycle on Rushyard's FieldAthletePro or the original FieldAthlete.

Python 3.11 + tools/athlete-requirements.txt:
    python tools/motion/blender_review.py
or blender -b -t 4 --python tools/motion/blender_review.py -- --csv path/to/sprint.csv

Each CSV row is one sample in [0, 1). Units: x is a stride fraction, lift and
hip in cm, toe up / torso forward / shoulder forward / elbow flex in degrees.
The right side is offset by half a cycle. The exported blend is independent
of the source. The JSON and per-frame CSV measure the evaluated mesh.
"""
import argparse
import csv
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Quaternion, Vector
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "art/pro/FieldAthletePro.blend"
if not SOURCE.is_file():
    SOURCE = ROOT / "art/pro/FieldAthlete.blend"
FOLDER = ROOT / "art/MotionLab"
COLUMNS = "phase x lift toe hip lean shoulder elbow".split()
Y = Vector((0, 1, 0))
Z = Vector((0, 0, 1))
SIDES = ("A", "B")


def get_args():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--csv", type=Path, default=FOLDER / "sprint.csv")
    p.add_argument("--out", type=Path, default=FOLDER)
    p.add_argument("--stride", type=float, default=440.0, help="stride distance, cm")
    p.add_argument("--seconds", type=float, default=.45, help="seconds per stride")
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    args = p.parse_args(argv)
    if not 100 <= args.stride <= 700 or not .18 <= args.seconds <= 2:
        p.error("unexpected stride or duration")
    return args


def read_curve(path):
    with path.open(newline="", encoding="utf-8-sig") as f:
        curve = [{k: float(row[k]) for k in COLUMNS} for row in csv.DictReader(f)]
    n = len(curve)
    if n < 8 or n % 2 or any(abs(r["phase"] - i/n) > 1e-4 for i, r in enumerate(curve)):
        raise ValueError("Need an even number of at least 8 equally spaced samples in [0,1).")
    if not all(math.isfinite(v) for r in curve for v in r.values()):
        raise ValueError("Non-finite sample.")
    return curve


def pitch(deg):
    # X faces forward, Y points left. UE's positive pitch raises the toes.
    return Quaternion(Y, -math.radians(deg))


def measure_rig(rig):
    rest = {b.name: b.head_local.copy() for b in rig.data.bones}
    metrics = {}
    for s in SIDES:
        def link(a, b):
            diff = rest[b + s] - rest[a + s]
            return math.hypot(diff.x, diff.z)
        metrics[s] = dict(femur_cm=link("Thigh", "Shin"), tibia_cm=link("Shin", "Shoe"),
                          ankle_cm=rest["Shoe" + s].z, upper_arm_cm=link("Bicep", "Fore"))
    return rest, metrics


def shoe_vertices(player, side):
    ids = {vg.index for vg in player.vertex_groups if vg.name in ("Shoe"+side, "Toe"+side)}
    verts = [v.index for v in player.data.vertices
             if sum(g.weight for g in v.groups if g.group in ids) > .99]
    if not verts:
        raise ValueError("No rigid shoe geometry")
    return np.array(verts)


def sole_regions(player, ids):
    """Fixed material vertices in rest space. Positive X points toward the toes."""
    sole = {v for p in player.data.polygons
            if player.data.materials[p.material_index].name.split(".")[0] == "Sole"
            for v in p.vertices}
    regions = {}
    for side, shoe in ids.items():
        flat = np.array([i for i, v in enumerate(shoe) if v in sole], dtype=int)
        if not len(flat):
            raise ValueError(f"No Sole material for foot {side}")
        xyz = np.array([player.data.vertices[v].co for v in shoe[flat]])
        x, y = xyz[:, 0], np.abs(xyz[:, 1])
        length = (x - x.min()) / np.ptp(x)
        center = (y.min() + y.max()) / 2
        # The medial edge is closer to the midline on BOTH shoes. Use the
        # front quarter of the sole, covering its flexing tip and studs.
        regions[side] = {
            "sole": flat,
            "heel": flat[length <= .35],
            "big_toe": flat[(length >= .75) & (y < center)],
            "small_toe": flat[(length >= .75) & (y >= center)],
        }
        if any(not len(group) for group in regions[side].values()):
            raise ValueError(f"Invalid cleat regions for foot {side}")
    return regions


def pose(rig, frame, two, stride, metrics, prev):
    lean, hip = (sum(r[k] for r in two) / 2 for k in ("lean", "hip"))
    root = pitch(-lean)
    rotation = {"Base": root, "Head": pitch(.72 * lean), "Helmet": Quaternion()}
    for side, r, sign in zip(SIDES, two, (1, -1)):
        u, v = metrics[side]["femur_cm"], metrics[side]["tibia_cm"]
        toe = math.radians(r["toe"])
        height = .13 + max(8 + r["lift"], 8 * math.cos(toe) + max(8 * math.sin(toe), -20 * math.sin(toe)))
        x, down = stride * r["x"], hip - height
        span = min(u + v - .1, max(16, math.hypot(x, down)))
        flex = math.acos(max(-1, min(1, (span ** 2 - u ** 2 - v ** 2) / (2 * u * v))))
        theta = math.atan2(x, down) + math.atan2(v * math.sin(flex), u + v * math.cos(flex))
        thigh = pitch(math.degrees(theta) - 4.7)
        shin = pitch(6.4 - math.degrees(flex))
        rotation["Thigh"+side] = root.inverted() @ thigh
        rotation["Shin"+side] = shin
        rotation["Shoe"+side] = (thigh @ shin).inverted() @ pitch(r["toe"])
        rotation["Bicep"+side] = (root.inverted() @ pitch(r["shoulder"])
                                    @ Quaternion((1, 0, 0), math.radians(sign * 5)))
        rotation["Fore"+side] = Quaternion(Z, -sign * math.radians(21)) @ pitch(r["elbow"])
    if "Pelvis" in rig.pose.bones:
        # Distribute forward lean above the belt. Cancel parent rotations
        # at the leg roots to preserve the ground targets.
        rotation["Pelvis"] = pitch(lean * .66)
        rotation["Lumbar"] = pitch(-lean * .36)
        rotation["Chest"] = pitch(-lean * .30)
        rotation["Neck"] = pitch(.37 * lean)
        rotation["Head"] = pitch(.35 * lean)
        for side, sign, r in zip(SIDES, (1, -1), two):
            rotation["Thigh"+side] = rotation["Pelvis"].inverted() @ rotation["Thigh"+side]
            swing = math.sin(math.radians(r["shoulder"]))
            rotation["Clavicle"+side] = Quaternion(Z, math.radians(-sign * 5 * swing))
            rotation["Roll"+side] = Quaternion(Z, math.radians(-sign * 4 * swing))
            rotation["Hand"+side] = pitch(-6 + 4 * swing)
            rotation["Toe"+side] = pitch(max(0, -r["toe"]*.3 - r["lift"]*.45))
            for finger in ("Index", "Middle", "Ring", "Pinky", "Thumb"):
                for segment, amount in zip("123", (18, 23, 14)):
                    curl = (1 + .16 * swing) * amount
                    axis = (0, 1, 0) if finger == "Thumb" else (sign, 0, 0)
                    rotation[finger+segment+side] = Quaternion(axis, -math.radians(curl))
    for b in rig.pose.bones:
        ref = b.bone.matrix_local.to_quaternion()
        q = ref.inverted() @ rotation[b.name] @ ref
        if b.name in prev and prev[b.name].dot(q) < 0:
            q.negate()
        prev[b.name] = q.copy()
        b.rotation_mode = "QUATERNION"
        b.rotation_quaternion = q
        b.keyframe_insert(data_path="rotation_quaternion", frame=frame, group=b.name)
        if b.name == "Base":
            b.location = ref.inverted() @ (Vector((0, 0, hip)) - root @ (Z * 102))
            b.keyframe_insert(data_path="location", frame=frame, group=b.name)


def read_mesh(scene, rig, player, frame, shoe):
    scene.frame_set(frame)
    graph = bpy.context.evaluated_depsgraph_get()
    mesh = player.evaluated_get(graph).data
    positions = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", positions)
    positions = positions.reshape((-1, 3))
    if not np.isfinite(positions).all():
        raise ValueError(f"invalid geometry on frame {frame}")
    joints = {"Skull": rig.pose.bones["Helmet"].head.copy(), "Neck": rig.pose.bones["Head"].head.copy()}
    soles = {}
    for s, sign in zip(SIDES, (1, -1)):
        for name, bone in (("Hip", "Thigh"), ("Knee", "Shin"), ("Ankle", "Shoe"),
                           ("Shoulder", "Bicep"), ("Elbow", "Fore")):
            joints[name+s] = rig.pose.bones[bone+s].head.copy()
        # Auxiliary landmarks on rigid extremities, not extra bones on the game rig.
        for name, bone, point in (("Toe", "Shoe", (23, sign*22, 3)),
                                  ("Wrist", "Fore", (6.4, sign*35, 93))):
            b = rig.pose.bones[bone+s]
            joints[name+s] = b.matrix @ b.bone.matrix_local.inverted() @ Vector(point)
        soles[s] = positions[shoe[s]].copy()
    joints["Pelvis"] = (joints["HipA"] + joints["HipB"]) * .5
    joints["Chest"] = (joints["ShoulderA"] + joints["ShoulderB"]) * .5
    if "Pelvis" in rig.pose.bones:
        for b in rig.pose.bones:
            if b.name != "Base":
                joints[b.name] = b.head.copy()
    return joints, soles


def audit(scene, rig, player, curve, stride, out):
    ids = {s: shoe_vertices(player, s) for s in SIDES}
    regions = sole_regions(player, ids)
    loaded_end = .145  # Full support interval set by calibrate.py, before toe-off.
    float_limit = .5  # cm above turf in the loaded interval only
    n = len(curve)
    poses, frames = [], []
    last = None
    # Frame zero represents the previous cycle's last sample for seam testing.
    for i in range(-1, n+1):
        joints, soles = read_mesh(scene, rig, player, n if i == -1 else i+1, ids)
        if i >= 0:
            poses.append(joints)
            if i < n:
                for side, offset in zip(SIDES, (0, n//2)):
                    v = soles[side]
                    prev = last[side]
                    # Track the SAME material points while touching turf. A moving
                    # center of pressure at toe-off is not itself foot sliding.
                    common = (v[:, 2] <= 1.) & (prev[:, 2] <= 1.)
                    slide = None
                    if common.any():
                        displacement = v[common, :2] - prev[common, :2]
                        displacement[:, 0] += stride / n
                        slide = float(np.median(np.linalg.norm(displacement, axis=1)))
                    phase = curve[(i+offset)%n]["phase"]
                    loaded = phase <= loaded_end
                    clearance = {label+"_z_cm": float(v[region, 2].min())
                                 for label, region in regions[side].items()}
                    z = clearance["sole_z_cm"]
                    frames.append(dict(frame=i+1, side=side, phase=phase,
                                       min_z_cm=float(v[:, 2].min()), planted_points=int(common.sum()),
                                       slide_cm=slide, ankle_x_cm=joints["Ankle"+side].x,
                                       ankle_z_cm=joints["Ankle"+side].z, **clearance,
                                       loaded=loaded, signed_penetration_cm=min(z, 0.),
                                       floating=loaded and z > float_limit))
        last = soles
    with (out / "SprintFeet.csv").open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=frames[0])
        writer.writeheader()
        writer.writerows(frames)
    slides = [r["slide_cm"] for r in frames if r["slide_cm"] is not None]
    feet = {}
    for s in SIDES:
        samples = [r for r in frames if r["side"] == s]
        stance = [r for r in samples if r["loaded"]]
        feet[s] = {
            "foot": "left" if s == "A" else "right",
            "loaded_frames": [r["frame"] for r in stance],
            "loaded_clearance_cm": {
                name: {"min": min(r[name+"_z_cm"] for r in stance),
                       "max": max(r[name+"_z_cm"] for r in stance)}
                for name in regions[s]},
            "floating_frames": [r["frame"] for r in stance if r["floating"]],
            "penetrating_frames": [r["frame"] for r in samples if r["signed_penetration_cm"] < 0],
            "worst_signed_penetration_cm": min(r["signed_penetration_cm"] for r in samples),
            "min_clearance_frame": min(samples, key=lambda r: r["sole_z_cm"])["frame"],
        }
    result = {
        "feet": feet,
        "clearance_method": (
            "Lowest evaluated Sole vertex in each neutral-space region. Heel is rear 35%, "
            "big and small toe zones are inner and outer front quarter. Signed penetration "
            "is negative below turf. Floating means all studs are above the threshold "
            "during planned full support. A raised heel alone is allowed."),
        "loaded_phase_range": [0., loaded_end],
        "floating_threshold_cm": float_limit,
        "joint_seam_cm": max((poses[0][k]-poses[-1][k]).length for k in poses[0]),
        "sole_min_cm": min(r["min_z_cm"] for r in frames),
        "sole_max_cm": max(r["min_z_cm"] for r in frames),
        "frames_within_1cm_by_side": {s: sum(r["min_z_cm"] <= 1 for r in frames if r["side"] == s)
                                      for s in SIDES},
        "contact_frame_pairs": len(slides),
        "mean_slide_cm_per_contact_step": sum(slides)/len(slides) if slides else None,
        "peak_slide_cm_per_contact_step": max(slides, default=None),
        "method": "Median XY drift of corresponding rigid cleat vertices within 1 cm of ground on adjacent samples, after advancing stride. Includes seam. Both legs.",
    }
    if result["joint_seam_cm"] > .001:
        raise ValueError("Loop does not close")
    return poses, result


def finish(action, title):
    action.name = title
    for fc in action.fcurves:
        for k in fc.keyframe_points:
            k.interpolation = "LINEAR"
        fc.modifiers.new("CYCLES")


def build_review(scene, rig, poses):
    # Drawing actual joint-to-joint spans avoids showing the rig's short,
    # vertical edit-bone tails as the anatomical bone directions.
    graph = bpy.data.collections.new("Anatomy   A left   B right")
    scene.collection.children.link(graph)
    swatches = {}
    for side, name, color in (("A", "Left", (.13, .78, 1, 1)),
                              ("B", "Right", (1, .34, .06, 1)),
                              ("", "Center", (.88, .96, 1, 1))):
        m = bpy.data.materials.new(name)
        m.diffuse_color = color
        swatches[side] = m

    links = [("Skull", "Neck"), ("Neck", "Chest"), ("Chest", "Pelvis")]
    for s in SIDES:
        for line in (["Chest", "Shoulder"+s, "Elbow"+s, "Wrist"+s],
                     ["Pelvis", "Hip"+s, "Knee"+s, "Ankle"+s, "Toe"+s]):
            links.extend(zip(line, line[1:]))
    if "Pelvis" in rig.pose.bones:
        links = [(b.parent.name, b.name) for b in rig.pose.bones
                 if b.parent and b.parent.name != "Base"]
    for a, b in [(None, name) for name in dict.fromkeys(j for edge in links for j in edge)] + links:
        finger = b.startswith(("Index", "Thumb", "Middle", "Ring", "Pinky"))
        if a:
            bpy.ops.mesh.primitive_cylinder_add(vertices=10, radius=.42 if finger else 1.2, depth=1)
        else:
            bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=.8 if finger else 2.75)
        obj = bpy.context.object
        obj.name = f"{a} to {b}" if a else b
        obj.data.materials.append(swatches.get(b[-1], swatches[""]))
        obj.rotation_mode = "QUATERNION"
        graph.objects.link(obj)
        for c in list(obj.users_collection):
            if c != graph:
                c.objects.unlink(obj)
        for i, joints in enumerate(poses, 1):
            pos = joints[b]
            if a:
                delta = pos - joints[a]
                pos = (joints[a] + pos) * .5
                obj.scale.z = delta.length
                q = Z.rotation_difference(delta)
                if q.dot(obj.rotation_quaternion) < 0:
                    q.negate()
                obj.rotation_quaternion = q
                obj.keyframe_insert(data_path="rotation_quaternion", frame=i)
                obj.keyframe_insert(data_path="scale", frame=i, index=2)
            obj.location = pos + Vector((224, 0, 0))
            obj.keyframe_insert(data_path="location", frame=i)
        finish(obj.animation_data.action, obj.name + "   reference")

    scene.world = bpy.data.worlds.new("Studio")
    scene.world.color = (.008, .018, .033)
    bpy.ops.mesh.primitive_plane_add(size=1700)
    mat = bpy.data.materials.new("Floor")
    mat.diffuse_color = (.022, .043, .071, 1)
    bpy.context.object.data.materials.append(mat)
    for pt, power in [((420,-320,395), 3600000), ((-201,-151,240), 1200000),
                      ((100,280,320), 4800000)]:
        bpy.ops.object.light_add(type="AREA", location=pt)
        light = bpy.context.object
        light.rotation_euler = (Vector((112,0,100)) - light.location).to_track_quat("-Z","Y").to_euler()
        light.data.energy, light.data.size = power, 230
    bpy.ops.object.camera_add(location=(332, -850, 193))
    cam = bpy.context.object
    cam.rotation_euler = (Vector((112,0,100)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 475
    scene.camera = cam
    scene.render.resolution_x, scene.render.resolution_y = 1440, 810
    scene.render.resolution_percentage = 100
    rig.hide_set(True)
    bpy.ops.object.select_all(action="DESELECT")
    for area in bpy.context.screen.areas:
        if area.type == "VIEW_3D":
            view = area.spaces.active
            view.region_3d.view_perspective = "CAMERA"
            view.overlay.show_overlays = False
            view.shading.color_type = "MATERIAL"
    scene.frame_set(1)


def main():
    args = get_args()
    curve = read_curve(args.csv)
    n = len(curve)
    args.out.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, n
    scene.render.fps = round(n / args.seconds)
    scene.render.fps_base = scene.render.fps * args.seconds / n
    rig, player = bpy.data.objects["Rig"], bpy.data.objects["FieldAthlete"]
    rest, metrics = measure_rig(rig)
    prev = {}
    for i in range(n+1):
        pose(rig, i+1, [curve[i%n], curve[(i+n//2)%n]], args.stride, metrics, prev)
    finish(rig.animation_data.action, "Rushyard   Sprint")
    poses, result = audit(scene, rig, player, curve, args.stride, args.out)
    report = dict(source=SOURCE.name, curve=args.csv.name, samples=n, stride_cm=args.stride,
                  seconds=args.seconds, rest_cm={k:list(v) for k,v in rest.items()},
                  links=metrics, audit=result)
    (args.out/"SprintAudit.json").write_text(json.dumps(report, indent=2)+"\n")
    print(json.dumps(result, indent=2), flush=True)
    build_review(scene, rig, poses)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str((args.out/"SprintReview.blend").resolve()),
                               compress=True, copy=True)


if __name__ == "__main__":
    main()
