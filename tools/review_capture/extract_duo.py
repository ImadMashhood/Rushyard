"""Fit both actors in ROEwrestling's Dropkick reference independently."""
from pathlib import Path
import os
import sys

import torch
import cv2
import numpy as np

base = Path.home() / '.cache/rushyard-athlete'
out = base / 'review_capture'
gem = base / 'tackle/GEM-X'
sys.path[:0] = [str(Path(__file__).resolve().parents[1] / 'field/tackle'), str(gem)]
from extract import solve


# Frame ID, then center x/y and crop size for each actor on the 192 x 108 sheet.
keys = [
    [138, 65, 64, 76, 192, 66, 68],
    [144, 80, 64, 74, 185, 67, 69],
    [150, 97, 64, 73, 177, 68, 71],
    [156, 109, 61, 73, 168, 67, 72],
    [159, 114, 59, 72, 161, 66, 75],
    [162, 120, 52, 69, 155, 65, 75],
    [165, 126, 43, 57, 151, 65, 72],
    [168, 128, 39, 53, 147, 64, 70],
    [171, 127, 38, 55, 145, 64, 69],
    [174, 124, 42, 61, 144, 67, 67],
    [177, 125, 46, 63, 142, 70, 68],
    [180, 120, 56, 60, 143, 75, 67],
    [183, 116, 62, 55, 144, 79, 65],
    [186, 114, 71, 51, 147, 79, 65],
    [189, 112, 83, 49, 148, 80, 61],
    [192, 110, 91, 51, 150, 82, 65],
    [195, 110, 93, 54, 150, 82, 62],
]


def read(name, rows, width=192):
    rows = np.array(rows)
    ids = np.arange(rows[0, 0], rows[-1, 0] + 1)
    source = out / name
    cap = cv2.VideoCapture(str(source))
    if not cap.isOpened():
        raise FileNotFoundError(source)
    frames = []
    try:
        # Sequential decoding keeps GIF and WebM timestamps from changing the samples.
        for _ in range(int(ids[0])):
            cap.grab()
        for frame_id in ids:
            ok, frame = cap.read()
            if not ok:
                raise ValueError(f'{source} is missing frame {frame_id}')
            frame = cv2.resize(frame, (1024, 576))
            frames.append(cv2.cvtColor(frame, cv2.COLOR_BGR2RGB))
    finally:
        cap.release()
    boxes = np.stack([np.interp(ids, rows[:, 0], col) for col in rows.T[1:]], 1)
    return frames, (boxes.reshape(len(ids), -1, 3) * (1024 / width)).astype('f'), ids


if __name__ == '__main__':
    torch.set_num_threads(3)
    os.chdir(gem)
    solve({'dropkick': read('dropkick.webm', keys)}, out, gem, {'dropkick': 165}, fps=50.)
