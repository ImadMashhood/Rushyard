"""Cache only the tracked source frames. Run in the motion extraction environment."""

import argparse
import json
from pathlib import Path

import cv2

ROOT = Path(__file__).resolve().parent


def extract(film, output):
    data = json.loads((ROOT / "references/skills/football.json").read_text())
    cv2.setNumThreads(1)
    for i, clip in enumerate(data["clips"]):
        shuttle = clip["source"] == "combine"
        path = film / ("film/rb.mp4" if shuttle else "football/629070.mp4")
        cap = cv2.VideoCapture(str(path), cv2.CAP_FFMPEG, [cv2.CAP_PROP_N_THREADS, 2])
        if not cap.isOpened() or abs(cap.get(5) - clip["fps"]) > 0.001:
            raise ValueError(path)
        out = output / str(i)
        out.mkdir(parents=True, exist_ok=True)
        cap.set(cv2.CAP_PROP_POS_FRAMES, clip["frames"][0]["t"])
        for frame in clip["frames"]:
            t = frame["t"]
            ok, im = cap.read()
            if (
                not ok
                or round(cap.get(1)) != t + 1
                or im.shape[:2] != ((720, 1280) if shuttle else (576, 1024))
            ):
                raise RuntimeError(f"Wrong source at {path} frame {t}")
            if not cv2.imwrite(
                str(out / f"{t}.jpg"), im, [cv2.IMWRITE_JPEG_QUALITY, 92]
            ):
                raise OSError(out)
        cap.release()
        print(i, clip["name"], len(clip["frames"]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("film", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    extract(args.film, args.output)
