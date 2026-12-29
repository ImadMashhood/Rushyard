"""Inspect projected fits at and around the contact frame. Local QA only."""
from pathlib import Path
import sys
import numpy as np
import cv2

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'field/tackle'))
from review import EDGES

OUT = Path.home() / '.cache/rushyard-athlete/review_capture'
BODY = sorted({i for pair in EDGES for i in pair})
CLIPS = {
    'dropkick': ('dropkick.webm', [150, 159, 165, 168, 180, 190]),
    'high_catch': ('/tmp/rymotion/football/629070.mp4', [3492, 3502, 3507, 3510, 3516, 3525]),
    'combined': ('/tmp/rymotion/football/629070.mp4', [5332, 5338, 5345, 5350, 5355, 5360]),
    'arm_sweep': ('1.gif', [347, 349, 352, 357, 362, 368])
}


def review_fit(name, source, samples):
    z = np.load(OUT / (name + '.npz'))
    ids, obs = z['ids'], z['observed']
    xyz = z['xyz']
    actors = 3 if name == 'combined' else 2
    assert np.isfinite(xyz).all() and xyz.shape == obs.shape == (actors, len(ids), 77, 3)
    s = xyz @ z['K'].T
    pred = s[..., :2] / s[..., 2:]
    delta = np.linalg.norm(pred - obs[..., :2], axis=-1)[:, :, BODY]
    valid = obs[:, :, BODY, 2] > .4
    for role in range(actors):
        print(name, role, 'visible %', round(valid[role].mean() * 100),
              'detector vs model residual px p50/p90',
              np.round(np.percentile(delta[role][valid[role]], [50, 90]), 1))
    cap = cv2.VideoCapture(str(OUT / source))
    imgs = []
    for _ in range(int(ids[0])):
        cap.grab()
    for j, frame in enumerate(ids):
        ok, pic = cap.read()
        if frame not in samples:
            continue
        assert ok
        pic = cv2.resize(pic, (1024, 576))
        for role, color in enumerate([(0, 231, 255), (255, 255, 0), (212, 72, 222)][:actors]):
            pts = np.rint(pred[role, j]).astype(int)
            for a, b in EDGES:
                cv2.line(pic, tuple(pts[a]), tuple(pts[b]), color, 3, cv2.LINE_AA)
        cv2.putText(pic, str(frame), (10, 52), 0, 1.5, (255, 255, 255), 3)
        imgs.append(cv2.resize(pic, (450, 253)))
    cap.release()
    assert len(imgs) == len(samples)
    preview = np.vstack([np.hstack(imgs[:3]), np.hstack(imgs[3:])])
    cv2.imwrite(str(OUT / (name + '_fit.jpg')), preview)


if __name__ == '__main__':
    for key, (source, samples) in CLIPS.items():
        review_fit(key, source, samples)
