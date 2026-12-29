"""Show 24 targets from track_feet.py's untouched HALPE-26 CSV.

python tools/motion/feet_overlay.py film/ feet/dash-000505 /tmp/frame.png --frame 541
Without --frame the clearest separated feet are selected automatically.
Use an .mp4 output to review a range, e.g. --frame 541 --end 607 (exclusive).
Each foot uses one heel and one confidence-weighted toe, plus the ankle joint.
"""
import argparse
import csv
from fractions import Fraction
import json
from pathlib import Path
import subprocess

import cv2
import numpy as np

from track_feet import LANDMARKS

BG, MUTED, DIM, WHITE = (27, 19, 12), (196, 178, 155), (65, 49, 35), (249, 249, 242)
LEFT, RIGHT, MID, LOW = (197, 237, 64), (66, 161, 255), (240, 237, 237), (161, 161, 161)
AA = cv2.LINE_AA
AXIAL = (0, 17, 18, 19)
FEET = [(15, 20, 22), (16, 21, 23)]
LINKS = [(17, 0), (0, 18), (18, 19)] + [
    (a if a in AXIAL else a+s, b+s) for s in (0, 1)
    for a, b in ((0, 1), (1, 3), (18, 5), (5, 7), (7, 9), (5, 11), (19, 11),
                 (11, 13), (13, 15), (15, 20), (15, 22), (20, 22))]


def display_targets(raw):
    """Preserve 00–19, remap heels to 20–21 and merge toe pairs into 22–23.

    Raw shape is (..., 26, 3), with the last axis containing x, y and score.
    A missing toe contributes no position and lowers the mean score.
    """
    if raw.shape[-2:] != (26, 3):
        raise ValueError("Expected raw HALPE-26 landmarks")
    points = np.zeros((*raw.shape[:-2], 24, 3), dtype=float)
    points[..., :20, :] = raw[..., :20, :]
    points[..., 20:22, :] = raw[..., 24:26, :]
    big, small = raw[..., 20:22, :], raw[..., 22:24, :]
    weights = big[..., 2:] + small[..., 2:]
    weighted_xy = big[..., :2]*big[..., 2:] + small[..., :2]*small[..., 2:]
    np.divide(weighted_xy, weights, out=points[..., 22:, :2], where=weights > 0)
    points[..., 22:, 2:] = weights / 2
    return points


def color(j):
    if j in AXIAL:
        return MID
    return LEFT if j in (1, 3, 5, 7, 9, 11, 13, 15, 20, 22) else RIGHT


def text(dst, msg, x, y, ink=WHITE, scale=.68, weight=1):
    cv2.putText(dst, msg, (x, y), cv2.FONT_HERSHEY_DUPLEX, scale, ink, weight, AA)


def line(dst, p, q, ink=DIM, width=1):
    cv2.line(dst, tuple(p), tuple(q), ink, width, AA)


def crop(dst, frame, points, center, span, selected, threshold, detail=False):
    """Draw in crop coordinates so labels can never spill into the other panels."""
    h, w = dst.shape[:2]
    k = min(h, w)/span
    delta = np.array([w/2, h/2]) - k*center
    dst[:] = cv2.warpAffine(frame, np.float32([[k, 0, delta[0]], [0, k, delta[1]]]),
                            (w, h), flags=cv2.INTER_CUBIC, borderValue=DIM)
    pos = np.rint(points[:, :2]*k + delta).astype(int)
    score = points[:, 2]
    seen = {j for j in selected if score[j] > 0 and np.all(pos[j] >= 0) and np.all(pos[j] < (w, h))}
    busy = np.zeros((h, w), dtype=np.uint8)
    for a, b in LINKS:
        if a not in seen or b not in seen:
            continue
        p, q = pos[a], pos[b]
        cv2.line(busy, p, q, 1, 43)
        if min(score[a],score[b]) < threshold:
            for i in range(0, 12, 2):
                line(dst, p+(q-p)*i//12, p+(q-p)*(i+1)//12, LOW, 3)
        else:
            line(dst, p, q, BG, 7)
            line(dst, p, q, color(b), 4)
    # Place IDs in adjacent free space. Prefer the anatomical side and penalize
    # leaders passing through another label. Keep the source pixels unshifted.
    taken = []
    for j in sorted(seen, key=lambda j: (j in (1, 2, 3, 4), j)):
        p = pos[j]
        ink = color(j) if score[j] >= threshold else LOW
        if not detail and j >= 20:
            continue  # labels for the foot landmarks live in their enlarged views
        direction = -1 if color(j) == LEFT else 1
        for distance in (58, 96, 135, 180):
            angles = np.arange(0, 2*np.pi, np.pi/12.)
            arc = np.column_stack([direction*np.cos(angles), np.sin(angles)])
            targets = np.rint(p + arc*distance).astype(int)
            valid = ((targets >= 20) & (targets < (w-20, h-20))).all(axis=1)
            valid &= busy[targets[:,1].clip(0,h-1),targets[:,0].clip(0,w-1)] == 0
            nodes = np.array([pos[k] for k in seen] + taken)
            valid &= (((targets[:, None] - nodes)**2).sum(axis=2) > 40**2).all(axis=1)
            if taken:
                for t in (.25, .5, .75):
                    mids = p + t*(targets-p)
                    valid &= (((mids[:, None] - taken)**2).sum(axis=2) > 20**2).all(axis=1)
            if not valid.any():
                continue
            q = targets[np.argmax(valid * (2 + np.cos(angles)))]
            taken.append(q)
            line(dst, p, q, BG, 3)
            line(dst, p, q, ink, 1)
            cv2.line(busy,p,q,1,39)
            cv2.circle(dst, q, 18, BG, -1, AA)
            cv2.circle(dst, q, 18, ink, 2, AA)
            text(dst, f"{j:02}", q[0]-11, q[1]+6, ink, .55)
            break
    for j in seen:
        ink = color(j) if score[j] >= threshold else LOW
        radius = 7 if detail or 5<=j<20 else 4
        cv2.circle(dst, pos[j], radius+2, BG, -1, AA)
        cv2.circle(dst, pos[j], radius, ink, -1, AA)


def draw(frame, points, idx, time, threshold, center, span):
    image = np.full((1080, 1920, 3), BG, np.uint8)
    scores = points[:,2]
    def value(j):
        return f"{scores[j]:.2f}" if scores[j] else "  --"
    text(image, "RUSHYARD", 38, 59, LEFT, 1.13, 2)
    text(image, "MOTION STUDY   /   24 TARGETS", 328, 57, WHITE, .77)
    text(image, f"FRAME    {idx:06}", 1323, 58, WHITE, .78, 2)
    text(image, f"{time:09.3f} s", 1668, 58, MUTED, .79)
    line(image, (38, 87), (1882, 87), DIM, 2)
    if not scores.any():
        text(image, "TARGET LOST", 803, 540, LOW, 1.3, 2)
        return image
    crop(image[108:1008, 510:1410], frame, points, center, span, range(24), threshold)
    text(image, "BODY", 38, 143, WHITE, .82, 2)
    text(image, "LEFT", 227, 143, LEFT, .68)
    text(image, "RIGHT", 371, 143, RIGHT, .68)
    for row, j in enumerate(range(1,17,2)):
        y = 206 + row*64
        text(image, LANDMARKS[j][5:].capitalize(), 38, y, WHITE, .71)
        for k, x in [(j, 213), (j+1, 363)]:
            ink = color(k) if scores[k] >= threshold else LOW
            text(image, f"{k:02}", x, y, ink, .57)
            text(image, value(k), x+45, y, WHITE, .68)
            line(image, (x,y+16), (x+103,y+16), DIM, 4)
            if scores[k]:
                line(image, (x,y+16), (x+int(103*scores[k]),y+16), ink, 4)
    line(image, (38,700), (468,700), DIM)
    text(image, "MIDLINE", 38, 746, WHITE, .75, 2)
    text(image, "SCORE", 385, 746, MUTED, .61)
    for row,j in enumerate(AXIAL):
        y = 806 + row*60
        text(image, f"{j:02}", 38, y, MUTED, .61)
        text(image, LANDMARKS[j].capitalize(), 94, y)
        line(image, (216,y-7), (361,y-7), DIM, 4)
        if scores[j]:
            line(image, (216,y-7), (216+int(145*scores[j]),y-7), MID if scores[j]>=threshold else LOW, 4)
        text(image, value(j), 398, y)
    for side, joints in enumerate(FEET):
        y = 108 + side*459
        ink = (LEFT,RIGHT)[side]
        text(image, ("LEFT","RIGHT")[side]+"  FOOT", 1450, y+35, ink, .79, 2)
        valid = [j for j in joints if scores[j] > 0]
        if valid:
            xy = points[valid,:2]
            width = max(.16*span, 1.18*np.ptp(xy[:,0]), 1.6*np.ptp(xy[:,1]))
            crop(image[y+58:y+339,1450:1882],frame,points,(xy.min(0)+xy.max(0))/2,
                 width, joints,threshold,True)
        else:
            text(image, "No detection", 1575, y+200, LOW)
        for i, j in enumerate(joints):
            x = 1450 + i*148
            text(image, ("Ankle","Heel","Toe (merged)")[i], x, y+375, MUTED, .59)
            text(image, f"{j:02}", x, y+412, ink if scores[j]>=threshold else LOW, .55)
            text(image, value(j), x+36, y+412, WHITE, .64)
    line(image, (38,1026), (1882,1026), DIM)
    text(image, f"DASHED   /   SCORE BELOW {threshold:.2f}", 38, 1061, MUTED, .62)
    text(image, "2D estimates    /    Toe position uses both toe scores as weights", 535, 1061, MUTED, .63)
    text(image, f"{int((scores >= threshold).sum()):02} / 24   AT OR ABOVE LIMIT", 1518, 1061, WHITE, .64)
    return image


def read(directory):
    meta = json.loads((directory/"meta.json").read_text())
    with (directory/"joints.csv").open(newline="") as f:
        rows = list(csv.DictReader(f))
    if len(rows) != meta["frames"]*26 or any(r["joint"]!=LANDMARKS[i%26] or
            int(r["frame"])!=meta["start"]+i//26 for i,r in enumerate(rows)):
        raise ValueError(f"Expected consecutive frame-aligned HALPE-26 data in {directory}")
    points = np.array([[float(r[k] or 0) for k in ("x","y","confidence")] for r in rows])
    return meta, points.reshape(-1,26,3), [float(r["time_s"]) for r in rows[::26]]


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("film",type=Path,help="directory containing original clips")
    cli.add_argument("tracks",type=Path,help="directory containing HALPE joints.csv and meta.json")
    cli.add_argument("out",type=Path,help="local .jpg, .png or silent .mp4")
    cli.add_argument("--frame",type=int,help="absolute frame number in source video")
    cli.add_argument("--end",type=int,help="exclusive final frame for video")
    args = cli.parse_args()
    meta, raw, timestamps = read(args.tracks)
    pts = display_targets(raw)
    movie = args.out.suffix.lower()==".mp4"
    if not movie and (args.end is not None or args.out.suffix.lower() not in (".jpg",".png")):
        cli.error("Specify a still image without --end or an .mp4 file")
    start = meta["start"] if args.frame is None else args.frame
    if not movie and args.frame is None:
        feet = pts[:,20:]
        separation = np.linalg.norm(pts[:,15,:2]-pts[:,16,:2],axis=1)
        scores = feet[:,:,2].mean(axis=1) + pts[:,:,2].min(axis=1)*.32
        start += int(np.argmax(scores + .19*separation/max(1,np.max(separation))))
    end = (meta["end"] if args.end is None else args.end) if movie else start+1
    if not meta["start"] <= start < end <= meta["end"]:
        cli.error("Frame range must lie within tracked frames")
    source = args.film/Path(meta["source"]).name
    if args.out.resolve()==source.resolve():
        cli.error("Output cannot overwrite source video")
    cv2.setNumThreads(1)
    cap = cv2.VideoCapture(str(source))
    if not cap.isOpened() or not cap.set(cv2.CAP_PROP_POS_FRAMES,start):
        raise OSError(f"Unable to open and seek {source}")
    args.out.parent.mkdir(exist_ok=True, parents=True)
    process = None
    if movie:
        process = subprocess.Popen(["ffmpeg","-y","-loglevel","error","-f","rawvideo","-pix_fmt","bgr24",
                "-s","1920x1080","-r",str(Fraction(meta["fps"]).limit_denominator(100000)),
                "-i","-","-an","-c:v","libx264","-threads","3","-preset","veryfast","-crf","16",
                "-pix_fmt","yuv420p","-movflags","+faststart",str(args.out)],stdin=subprocess.PIPE)
    center, span = None, 1.
    try:
        for index in range(start, end):
            i = index-meta["start"]
            ok, frame = cap.read()
            if not ok or frame.shape[:2] != (meta["height"], meta["width"]):
                raise OSError(f"Source mismatch at frame {index}")
            points = pts[i]
            xy = points[points[:,2]>0,:2]
            if len(xy):
                mid = (xy.min(0)+xy.max(0))/2
                center = mid if center is None else center*.55+mid*.45
                span = max(24., 2.46*np.abs(xy-center).max(), span*.975)
            card = draw(frame, points, index, timestamps[i], meta["threshold"], center, span)
            if process:
                process.stdin.write(card.tobytes())
            elif not cv2.imwrite(str(args.out), card):
                raise OSError(f"Cannot write output {args.out}")
    finally:
        cap.release()
        if process:
            process.stdin.close()
            if process.wait():
                raise RuntimeError("FFmpeg failed to encode overlay")
    print(f"{args.tracks.name} [{start},{end})  {args.out}")


if __name__=="__main__":
    main()
