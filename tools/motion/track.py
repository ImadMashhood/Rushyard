#!/usr/bin/env python3
"""Track a single athlete through one continuous camera shot.

python tools/motion/track.py practice.mp4 output --start 100 --end 220 --seed 740 382 --video
python tools/motion/track.py repair output another_output

Source frames start at 0 and end is exclusive. Seed the athlete's torso in
source pixels. Reset on every camera cut. The first run downloads two verified
OpenMMLab ONNX archives. Further runs can operate offline. Keep source video
and diagnostic overlays outside the project, e.g. in a temporary directory.
"""
import argparse
import csv
from fractions import Fraction
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from urllib.request import urlopen
from zipfile import ZipFile

import cv2
import numpy as np
import onnxruntime as ort

BASE = "https://download.openmmlab.com/mmpose/v1/projects/rtmposev1/onnx_sdk/"
MODELS = {
    "detector": ("yolox_tiny_8xb8-300e_humanart-6f3252f9.zip",
                 "36e09ca555916253fa1b5d51bec01e48e98e1f0af966c51ce3e844d8c8fc4cfc"),
    "pose": ("rtmpose-m_simcc-body7_pt-body7_420e-256x192-e48f03d0_20230504.zip",
             "f7fbb6c5c11a1bb70f3d445e4ddec5d144ea89ad5649c081ef976f9b24a0b741"),
}
JOINTS = ["nose"] + [side + "_" + limb for limb in
                    ("eye", "ear", "shoulder", "elbow", "wrist", "hip", "knee", "ankle")
                    for side in ("left", "right")]
BONES = [(0, 1), (0, 2), (1, 3), (2, 4), (5, 6), (11, 12)] + [
    (a + side, b + side) for side in (0, 1)
    for a, b in ((3, 5), (5, 7), (7, 9), (5, 11), (11, 13), (13, 15))]


def session(kind, cache, threads):
    filename, digest = MODELS[kind]
    cache.mkdir(exist_ok=True, parents=True)
    path = cache / filename
    if path.exists():
        data = path.read_bytes()
    else:
        with urlopen(BASE + filename, timeout=120) as response:
            data = response.read()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Model checksum mismatch for {filename}")
    if not path.exists():
        with tempfile.NamedTemporaryFile(dir=cache, delete=False) as out:
            out.write(data)
        os.replace(out.name, path)
    with ZipFile(io.BytesIO(data)) as archive:
        model = archive.read(next(k for k in archive.namelist() if k.endswith("/end2end.onnx")))
    opts = ort.SessionOptions()
    opts.intra_op_num_threads = threads
    opts.inter_op_num_threads = 1
    return ort.InferenceSession(model, opts, providers=["CPUExecutionProvider"])


def detect(model, frame):
    h, w = frame.shape[:2]
    k = 416 / max(h, w)
    W, H = round(w * k), round(h * k)
    data = np.full((416, 416, 3), 114, np.float32)
    data[:H, :W] = cv2.resize(frame, (W, H))
    boxes = model.run(None, {"input": data.transpose(2, 0, 1)[None]})[0][0]
    boxes = boxes[boxes[:, 4] >= .12]
    boxes[:, [0, 2]] = np.clip(boxes[:, [0, 2]] * w/W, 0, w)
    boxes[:, [1, 3]] = np.clip(boxes[:, [1, 3]] * h/H, 0, h)
    return boxes[(boxes[:, 3] - boxes[:, 1] > 26) & (boxes[:, 2] - boxes[:, 0] > 10)]


def pose(model, frame, box):
    cx, cy = (box[:2] + box[2:4]) * .5
    scale = max((box[2]-box[0])/192, (box[3]-box[1])/256) * 1.25
    origin = np.array([cx - 96*scale, cy - 128*scale], dtype=np.float32)
    crop = cv2.warpAffine(frame, np.float32([[scale, 0, origin[0]], [0, scale, origin[1]]]),
                          (192, 256), flags=cv2.INTER_LINEAR | cv2.WARP_INVERSE_MAP)
    data = crop[:, :, ::-1].astype(np.float32)
    data -= [123.675, 116.28, 103.53]
    data /= [58.395, 57.12, 57.375]
    sx, sy = (r[0] for r in model.run(None, {"input": data.transpose(2, 0, 1)[None]}))
    xy = np.column_stack((sx.argmax(1), sy.argmax(1))) * (.5 * scale) + origin
    scores = np.minimum(sx.max(1), sy.max(1)).clip(0, 1)
    scores[((xy < 0) | (xy >= frame.shape[1::-1])).any(axis=1)] = 0
    return np.column_stack((xy, scores))


def torso_colors(frame, box):
    x, y, x2, y2 = box[:4]
    w, h = x2-x, y2-y
    patch = frame[int(y+.2*h):int(y+.58*h), int(x+.3*w):int(x+.7*w)]
    hsv = cv2.cvtColor(patch, cv2.COLOR_BGR2HSV)
    h = cv2.calcHist([hsv], [0, 1, 2], None, [6, 3, 4], [0, 180, 0, 256, 0, 256])
    return h/h.sum()


class Athlete:
    """Velocity, scale and appearance gated association. No fabricated poses on gaps."""
    def __init__(self, seed=None):
        self.seed = seed
        self.center = None
        self.velocity = np.zeros(2)
        self.missed = 0

    def match(self, frame, boxes):
        winner = None
        best = np.inf
        if self.missed >= 8:  # Do not restart on another player after losing the target.
            return None
        for box in boxes:
            xy = (box[:2]+box[2:4])*.5
            size = max(box[2]-box[0], box[3]-box[1])
            confidence = box[4]
            if self.center is None:
                if self.seed is None:
                    distance = np.linalg.norm(xy - np.array(frame.shape[1::-1]) * .5)
                    score = distance/frame.shape[1] - .5*confidence - size/frame.shape[0]
                else:
                    distance = np.linalg.norm(xy-self.seed)
                    if distance > max(size * .95, .12*frame.shape[0]):
                        continue
                    score = distance/frame.shape[0] - .075*confidence
            else:
                ratio = size/self.size
                predicted = self.center + self.velocity*(self.missed+1)
                distance = np.linalg.norm(xy-predicted)/self.size
                if distance > .43 + .05*self.missed or not .53 < ratio < 1.8:
                    continue
                diff = cv2.compareHist(self.colors, torso_colors(frame, box), cv2.HISTCMP_BHATTACHARYYA)
                score = distance + .3*abs(np.log(ratio)) + .25*diff - .16*confidence
            if score < best:
                winner, best = box, score
        if winner is None:
            self.missed += 1
            return None
        xy = (winner[:2]+winner[2:4])*.5
        size = float(max(winner[2]-winner[0], winner[3]-winner[1]))
        colors = torso_colors(frame, winner)
        if self.center is not None:
            self.velocity = .48*self.velocity + .52*(xy-self.center)/(1+self.missed)
            colors = .88*self.colors + .12*colors
            size = .64*self.size + .36*size
        self.center, self.size, self.colors = xy, size, colors
        self.missed = 0
        return winner


def overlay(frame, athlete, joints, idx, timestamp, threshold):
    """A magnified, athlete-centered diagnostic with unsmoothed model positions."""
    ink, panel = (27, 19, 12), (45, 34, 24)
    paper, quiet, faint = (248, 246, 235), (186, 166, 144), (97, 82, 66)
    left, right, low = (200, 235, 63), (73, 169, 255), (162, 162, 162)
    canvas = np.full((800, 1280, 3), ink, np.uint8)

    def text(label, x, y, color=paper, size=.54, weight=1):
        cv2.putText(canvas, label, (x, y), cv2.FONT_HERSHEY_SIMPLEX, size, color, weight, cv2.LINE_AA)

    def line(a, b, color, thickness=1):
        cv2.line(canvas, a, b, color, thickness, cv2.LINE_AA)

    # Keep the left and right labels at fixed heights across the entire shot.
    text("RUSHYARD", 30, 49, left, .84, 2)
    text("MOTION STUDY    /    2D JOINTS", 225, 48, paper, .59)
    text("FRAME   %06d" % idx, 855, 49, paper, .63, 2)
    text("%09.3f s" % timestamp, 1101, 49, quiet, .63)
    line((30, 72), (1250, 72), faint)
    width = 664
    origin = np.array([308, 86])
    coords = np.zeros((17, 2), np.int32)
    if athlete.center is not None:
        k = width / (athlete.size * 1.17)
        offset = width/2 - k * athlete.center
        canvas[86:750, 308:972] = cv2.warpAffine(
            frame, np.float32([[k, 0, offset[0]], [0, k, offset[1]]]), (width, width),
            flags=cv2.INTER_CUBIC, borderValue=panel)
        coords = np.rint(joints[:, :2] * k + offset + origin).astype(np.int32)
    scores = joints[:, 2]
    visible = ((coords >= origin) & (coords < origin + width)).all(axis=1) & (scores > 0)
    for side, color, start in ((0, left, 30), (1, right, 1002)):
        text("LEFT" if not side else "RIGHT", start, 117, color, .74, 2)
        text("SCORE", start+187, 116, quiet, .51)
        for row, j in enumerate(range(1+side, len(JOINTS), 2)):
            y = 167 + 74 * row
            label = JOINTS[j].split("_")[1].capitalize()
            active = color if scores[j] >= threshold else low
            text("%02d" % j, start, y, active, .49, 2)
            text(label, start+45, y, paper, .62)
            text(f"{scores[j]:.2f}" if scores[j] else " -- ", start+194, y, active, .6, 2)
            line((start, y+19), (start+246, y+19), panel, 4)
            if scores[j]:
                line((start, y+19), (start+round(246*scores[j]), y+19), active, 4)
    for a, b in BONES:
        if not (visible[a] and visible[b]):
            continue
        color = (paper if a in (5, 11) and b == a+1 else left if b % 2 else right)
        if min(scores[a], scores[b]) < threshold:
            for step in range(0, 10, 2):
                p, q = coords[a], coords[b]-coords[a]
                line(p + q*step//10, p + q*(step+1)//10, low, 2)
        else:
            line(coords[a], coords[b], ink, 6 if b >= 5 else 3)
            line(coords[a], coords[b], color, 4 if b >= 5 else 1)
    # Offset labels with leader lines. At the face, several estimates can
    # coincide, so keep an exclusion zone around already placed labels.
    occupied = []
    for j in sorted(np.flatnonzero(visible), key=lambda i: (i < 5, -scores[i])):
        p = coords[j]
        color = paper if not j else left if j % 2 else right
        active = color if scores[j] >= threshold else low
        cv2.circle(canvas, p, 7 if j >= 5 else 4, ink, -1, cv2.LINE_AA)
        cv2.circle(canvas, p, 5 if j >= 5 else 3, active, -1, cv2.LINE_AA)
        direction = -1 if j % 2 else 1
        for dx, dy in [(48, 0), (50, -26), (50, 26), (66, -48), (66, 48), (94, 0),
                       (96, -24), (96, 24), (40, -64), (40, 64), (-50, 0), (-80, 32)]:
            q = p + [dx*direction, dy]
            if (np.any(q < origin+18) or np.any(q > origin+width-18)
                    or any(np.linalg.norm(q-r) < 34 for r in occupied)
                    or np.min(np.linalg.norm(q-coords[visible], axis=1)) < 25):
                continue
            occupied.append(q)
            line(p, q, active)
            cv2.circle(canvas, q, 14, ink, -1, cv2.LINE_AA)
            cv2.circle(canvas, q, 14, active, 1, cv2.LINE_AA)
            text("%02d" % j, q[0]-9, q[1]+5, active, .44)
            break
    if not visible.any():
        text("TARGET LOST", 530, 414, paper, 1, 2)
    text("00    Nose", 30, 735, paper, .59)
    text(f"{scores[0]:.2f}" if scores[0] else " -- ", 224, 735, paper, .6, 2)
    text("REVIEW" if np.any(scores[5:] < threshold) else "BODY TRACKED", 1002, 735, quiet, .59)
    text("DASHED   /   SCORE BELOW %.2f" % threshold, 30, 784, quiet, .5)
    text("Single-camera estimates     /     Check overlap and side swaps", 373, 784, quiet, .5)
    text("%02d / 17   ABOVE LIMIT" % int((scores >= threshold).sum()), 1002, 784, paper, .52)
    return canvas


def track(args):
    cap = cv2.VideoCapture(str(args.video_file))
    if not cap.isOpened():
        raise ValueError("Unreadable source video")
    fps = cap.get(cv2.CAP_PROP_FPS)
    w, h = (int(cap.get(k)) for k in (cv2.CAP_PROP_FRAME_WIDTH, cv2.CAP_PROP_FRAME_HEIGHT))
    if not fps > 0 or args.end is not None and args.end <= args.start or args.start < 0:
        raise ValueError("Invalid frame range or frame rate")
    if args.start and not cap.set(cv2.CAP_PROP_POS_FRAMES, args.start):
        raise RuntimeError("Cannot seek to start frame")
    out = args.out
    out.mkdir(exist_ok=True, parents=True)
    detector = None if args.window else session("detector", args.cache, args.threads)
    estimator = session("pose", args.cache, args.threads)
    if args.window:
        if not (0 <= args.window[0] < args.window[2] <= w and 0 <= args.window[1] < args.window[3] <= h):
            raise ValueError("--window needs x1 y1 x2 y2 within the source frame")
        roi = np.array(args.window, dtype=float)
        origin = .5 * (roi[:2]+roi[2:])
        half = .5 * (roi[2:]-roi[:2])
        focus = origin.copy()
    athlete = Athlete(args.seed)
    idx = args.start
    missing = []
    passes = np.zeros(len(JOINTS), dtype=int)
    ff = None
    if args.video:
        ff = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt",
                               "bgr24", "-s", "1280x800", "-r", str(Fraction(fps).limit_denominator(100000)),
                               "-i", "-", "-an", "-c:v", "libx264", "-crf", "17", "-preset", "veryfast",
                               "-threads", "3", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                               str(out/"overlay.mp4")], stdin=subprocess.PIPE)
    try:
        with (out/"joints.csv").open("w", newline="") as f, (out/"boxes.csv").open("w", newline="") as g:
            csvout, boxes = csv.writer(f), csv.writer(g)
            csvout.writerow(["frame", "time_s", "joint", "x", "y", "confidence"])
            boxes.writerow(["frame", "x1", "y1", "x2", "y2", "confidence"])
            while args.end is None or idx < args.end:
                read, frame = cap.read()
                if not read:
                    break
                timestamp = cap.get(cv2.CAP_PROP_POS_MSEC) / 1000
                if timestamp <= 0 and idx > 0:
                    timestamp = idx/fps
                if args.window:
                    box = np.r_[focus-half, focus+half, 0.]
                    athlete.center = focus
                    athlete.size = 2 * max(half)
                else:
                    box = athlete.match(frame, detect(detector, frame))
                joints = np.zeros((17, 3))
                if box is None:
                    missing.append(idx)
                    boxes.writerow([idx, "", "", "", "", 0])
                else:
                    joints = pose(estimator, frame, box)
                    if args.window:
                        torso = joints[[5, 6, 11, 12]]
                        if torso[:, 2].mean() > .30:
                            target = torso[:, :2].mean(axis=0)
                            target[1] += half[1]*.18
                            focus = np.clip(.64*focus+.36*target, origin-half*.8, origin+half*.8)
                        else:
                            focus = .65*focus+.35*origin
                        boxes.writerow([idx, *box[:4].round(4), ""])
                    else:
                        boxes.writerow([idx, *box.round(4)])
                passes += joints[:, 2] >= args.threshold
                for name, (x, y, score) in zip(JOINTS, joints):
                    csvout.writerow([idx, round(timestamp, 7), name, round(x, 3) if score else "",
                                     round(y, 3) if score else "", round(score, 5)])
                still = args.every and (idx-args.start) % args.every == 0
                if ff or still:
                    view = overlay(frame, athlete, joints, idx, timestamp, args.threshold)
                    if still and not cv2.imwrite(str(out/f"frame-{idx:06}.jpg"), view,
                                                 [cv2.IMWRITE_JPEG_QUALITY, 95]):
                        raise OSError("Could not save diagnostic frame")
                    if ff:
                        ff.stdin.write(view.tobytes())
                idx += 1
    finally:
        cap.release()
        if ff:
            ff.stdin.close()
            if ff.wait():
                raise RuntimeError("Overlay encode failed")
    if idx <= args.start or args.end is not None and idx < args.end:
        raise RuntimeError(f"Unexpected end of input at frame {idx}")
    info = dict(source=args.video_file.name, width=w, height=h, fps=fps, start=args.start,
                end=idx, frames=idx-args.start, missing_frames=missing,
                space="source pixels, top left origin, +y down", threshold=args.threshold, window=args.window,
                above_threshold=dict(zip(JOINTS, passes.tolist())), models=MODELS,
                notes="Raw 2D model scores are not probabilities. Verify limb swaps, overlap and camera cuts.")
    (out/"meta.json").write_text(json.dumps(info, indent=2)+"\n")
    print(f"{out}: {idx-args.start} frames, {len(missing)} misses, "
          f"{passes[5:].mean()/(idx-args.start):.1%} body joints above threshold")
    if len(missing) == idx-args.start:
        raise RuntimeError("No athlete tracked. Check shot, seed and source dimensions.")


def side_path(difference, evidence):
    """Second-order binary Viterbi path on left-minus-right joint positions.

    A side inversion negates the separation vector. Penalizing acceleration
    more than speed keeps feet moving *through* each other at a crossing.
    Score both assignments using past and future evidence, favoring the raw
    labels when the two paths are close. Low-confidence joints get less vote.
    """
    n = len(difference)
    path = np.zeros(n, dtype=np.int8)
    if n < 3:
        return path
    x = np.stack([difference, -difference], axis=1)
    speed = x[1:, None, :] - x[:-1, :, None]
    acceleration = speed[1:, None, :, :] - speed[:-1, :, :, None]
    w = np.minimum(evidence[:-1], evidence[1:])
    motion = np.linalg.norm(speed, axis=-1) * w[:, None, None, :]
    accel = np.linalg.norm(acceleration, axis=-1) * np.minimum(w[:-1], w[1:])[:, None, None, None, :]
    # Prefer continuity, but never infer which anatomical side was visible
    # through a completely missing frame.
    change = np.array([[0., .045], [.045, 0.]])
    prior = np.array([0., .014])
    costs = .14*motion.sum(axis=-1) + change + prior
    costs[~w.any(axis=1)] = prior
    acc = accel.sum(axis=-1)
    history = np.zeros((n, 2, 2), dtype=np.int8)
    score = costs[0] + prior[:, None]
    for i in range(2, n):
        candidates = score[:, :, None] + acc[i-2]
        history[i] = candidates.argmin(axis=0)
        score = candidates.min(axis=0) + costs[i-1]
    path[-2:] = np.unravel_index(score.argmin(), (2, 2))
    for i in range(n-1, 1, -1):
        path[i-2] = history[i, path[i-1], path[i]]
    return path.astype(bool)


def correct_sides(poses):
    """Return relabeled COCO poses and two swap masks. Never interpolate coordinates."""
    poses = np.asarray(poses, dtype=float)
    if poses.ndim != 3 or poses.shape[1:] != (17, 3):
        raise ValueError("Expected poses of shape (frames, 17, 3)")
    result = poses.copy()
    torso = poses[:, [5, 6, 11, 12]]
    length = np.linalg.norm(torso[:, :2, :2].mean(axis=1) -
                            torso[:, 2:, :2].mean(axis=1), axis=1)
    valid = length[(torso[:, :, 2] > .25).all(axis=1) & (length > 1)]
    flags = np.zeros((len(poses), 2), dtype=bool)
    if not len(valid) or len(poses) < 3:
        return result, flags
    span = float(np.median(valid))
    scale = np.clip(length, .6*span, 1.6*span) * 3
    for channel, start in enumerate((7, 13)):  # elbows + wrists, knees + ankles
        left, right = poses[:, start:start+4:2], poses[:, start+1:start+4:2]
        delta = (left[:, :, :2] - right[:, :, :2]) / scale[:, None, None]
        evidence = np.minimum(left[:, :, 2], right[:, :, 2])
        evidence = np.clip((evidence-.12)/.52, 0, 1)
        swapped = side_path(delta, evidence)
        flags[:, channel] = swapped
        result[swapped, start:start+4] = poses[swapped][:, [start+1, start, start+3, start+2]]
    return result, flags


def repair(directory):
    """Write a side-corrected alternate CSV with a per-frame audit trail."""
    with (directory/"joints.csv").open(newline="") as fh:
        rows = list(csv.DictReader(fh))
    if not rows or len(rows) % 17 or any(r["joint"] != JOINTS[i % 17] or
           int(r["frame"]) != int(rows[0]["frame"]) + i//17 for i, r in enumerate(rows)):
        raise ValueError(f"Expected contiguous COCO-17 rows in {directory}")
    arr = np.array([[float(r[k] or 0) for k in ("x", "y", "confidence")] for r in rows])
    fixed, flags = correct_sides(arr.reshape(-1, 17, 3))
    with (directory/"joints-corrected.csv").open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["frame", "time_s", "joint", "x", "y", "confidence"])
        for r, (x, y, c) in zip(rows, fixed.reshape(-1, 3)):
            writer.writerow([r["frame"], r["time_s"], r["joint"], x if c else "", y if c else "", c])
    with (directory/"side-review.csv").open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["frame", "swapped_arms", "swapped_legs"])
        for i, (arms, legs) in enumerate(flags):
            writer.writerow([rows[i*17]["frame"], int(arms), int(legs)])
    print(f"{directory.name}: {len(flags)} frames, {flags[:,0].sum()} arm and "
          f"{flags[:,1].sum()} leg frames relabeled. Review crossings visually.")


def main():
    if sys.argv[1:2] == ["repair"]:
        cli = argparse.ArgumentParser(description=repair.__doc__)
        cli.add_argument("dirs", type=Path, nargs="+")
        for directory in cli.parse_args(sys.argv[2:]).dirs:
            repair(directory)
        return
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("video_file", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--start", type=int, default=0)
    cli.add_argument("--end", type=int, help="exclusive")
    cli.add_argument("--seed", nargs=2, type=float, metavar=("X", "Y"))
    cli.add_argument("--window", nargs=4, type=float, metavar=("X1","Y1","X2","Y2"),
                     help="adaptive pose crop for a single camera-followed athlete, skips detection")
    cli.add_argument("--video", action="store_true", help="write silent overlay.mp4")
    cli.add_argument("--every", type=int, default=0, help="save every Nth overlay as a JPEG")
    cli.add_argument("--cache", type=Path, default=Path.home()/".cache/rushyard-motion")
    cli.add_argument("--threshold", type=float, default=.40)
    cli.add_argument("--threads", type=int, default=3)
    args = cli.parse_args()
    if not 0 < args.threshold <= 1 or args.threads < 1 or args.every < 0:
        cli.error("Require 0 < threshold <= 1, threads >= 1 and every >= 0")
    cv2.setNumThreads(1)
    track(args)


if __name__ == "__main__":
    main()
