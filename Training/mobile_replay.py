"""Export Gen 5 saved skeletons as vertical H.264 clips without touching the worker."""

import argparse
import json
import subprocess
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent
INK, TEXT, MUTED = "#09111c", "#eff6fc", "#adbfce"
BLUE, LIME = "#94ccff", "#c1f974"
PANELS = [(164, "GEN 4", BLUE, "#4877a1"), (674, "GEN 5", LIME, "#71954a")]
W, H = 720, 1280


@lru_cache(None)
def font(size, style):
    return ImageFont.truetype(
        f"/usr/share/fonts/google-noto/NotoSans-{style}.ttf", size
    )


def label(draw, x, y, s, size, color=TEXT, end=False, style="Bold"):
    draw.text(
        (x, y), s, fill=color, font=font(size, style), anchor="rm" if end else "lm"
    )


def backdrop(info, pending):
    im = Image.new("RGB", (W, H), INK)
    d = ImageDraw.Draw(im)
    label(d, 32, 37, "BREAKAWAY    /    RUN TEST", 23, MUTED)
    label(
        d,
        686,
        37,
        "IN TRAINING" if pending else "PASSED",
        23,
        "#ffc883" if pending else LIME,
        True,
    )
    label(
        d, 31, 101, f"Target   {info['top']:.1f} m/s", 52, TEXT, style="CondensedBlack"
    )
    label(d, 686, 108, f"Round {info['bestRound']}", 28, TEXT, True)
    for y, name, col, dark in PANELS:
        d.rounded_rectangle((18, y, 702, y + 491), radius=26, fill="#101f2e")
        label(d, 43, y + 41, name, 33, col, style="CondensedBlack")
        for j in range(4):
            h = y + 444 - j * 97
            d.line((19, h, 701, h), fill="#1b3041", width=1)
        d.line((19, y + 444, 701, y + 444), fill="#71849a", width=3)
    label(d, 32, 1221, "Forward distance  ·  1 m markings", 23, MUTED)
    return im


def frame(bg, info, i):
    im = bg.copy()
    d = ImageDraw.Draw(im)
    for key, (y, name, col, dark) in zip(("before", "after"), PANELS):
        path = info[key]
        root = path[i][0][0]
        offset = 355 - root * 194
        ground = y + 444
        pts = [(round(offset + 194 * x), round(ground - 194 * z)) for x, z in path[i]]
        label(d, 674, y + 41, f"{root - path[0][0][0]:.2f} m", 29, TEXT, True)
        for j in range(-14, 120):
            x = round(offset + 194 * j / 4)
            if 33 < x < 688:
                d.line(
                    (x, ground + 4, x, ground + (26 if j % 4 == 0 else 13)),
                    fill="#8197ac" if not j % 4 else "#435769",
                    width=4 if not j % 4 else 2,
                )

        def dot(xy, r, fill):
            x, z = xy
            d.ellipse((x - r, z - r, x + r, z + r), fill=fill)

        def limb(ids, width, color):
            xy = [pts[j] for j in ids]
            d.line(xy, color, width=width, joint="curve")
            for p in xy:
                dot(p, width // 2, color)

        for j, a in ((15, dark), (19, col)):
            limb([0, j, j + 1], 20, a)
            limb([j + 1, j + 2], 14, a)
            limb([j + 2, j + 3], 11, a)
            dot(pts[j + 1], 5, INK)
        limb([3, 7, 8, 9, 10], 13, dark)
        limb([0, 1, 2, 3, 4], 28, col)
        limb([4, 5, 6], 13, col)
        dot(pts[6], 22, col)
        limb([3, 11, 12, 13, 14], 19, "#101f2e")
        limb([3, 11, 12, 13, 14], 13, col)
        dot(pts[13], 4, INK)
        dot(pts[0], 6, INK)
    label(d, 686, 1221, f"{i / 30:.2f} s", 25, TEXT, True)
    d.rounded_rectangle((32, 1253, 688, 1260), 4, fill="#354859")
    d.rounded_rectangle((32, 1253, 39 + int(649 * i / 150), 1260), 4, fill=LIME)
    return im


def render(src, out, pending=False):
    info = json.JSONDecoder().raw_decode(src.read_text().split("const d=", 1)[1])[0]
    assert all(len(info[k]) == 151 for k in ("before", "after"))
    bg = backdrop(info, pending)
    name = (
        "Training" if pending else "Pass"
    ) + f"-{info['top']:.1f}-Round-{info['bestRound']}.mp4"
    cmd = [
        "ffmpeg",
        "-loglevel",
        "error",
        "-y",
        "-f",
        "rawvideo",
        "-pix_fmt",
        "rgb24",
        "-s",
        "720x1280",
        "-r",
        "30",
        "-i",
        "-",
        "-an",
        "-vcodec",
        "libx264",
        "-threads",
        "3",
        "-preset",
        "veryfast",
        "-crf",
        "17",
        "-pix_fmt",
        "yuv420p",
        "-movflags",
        "+faststart",
        str(out / name),
    ]
    with subprocess.Popen(cmd, stdin=subprocess.PIPE) as proc:
        for i in range(151):
            proc.stdin.write(frame(bg, info, i).tobytes())
        proc.stdin.close()
    if proc.returncode:
        raise RuntimeError(name)
    print(name, flush=True)
    return name


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("run", type=Path)
    ap.add_argument("output", type=Path)
    args = ap.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    stages = sorted(
        args.run.glob("stage-*.html"), key=lambda p: int(p.stem.split("-")[-1])
    )
    if not stages:
        ap.error("No passed stages yet")
    clips = [render(s, args.output) for s in stages]
    subprocess.run(
        [
            "ffmpeg",
            "-loglevel",
            "error",
            "-y",
            "-f",
            "concat",
            "-safe",
            "0",
            "-protocol_whitelist",
            "file,pipe",
            "-i",
            "pipe:0",
            "-c",
            "copy",
            "-movflags",
            "+faststart",
            "All-passes.mp4",
        ],
        input="".join(f"file 'file:{s}'\n" for s in clips),
        text=True,
        cwd=args.output,
        check=True,
    )
    current = args.run / "progress.html"
    if current.exists() and json.JSONDecoder().raw_decode(
        current.read_text().split("const d=", 1)[1]
    )[0]["level"] >= len(stages):
        render(current, args.output, True)
