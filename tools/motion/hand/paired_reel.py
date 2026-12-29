"""Compare two raw Unreal HandRecord playlists on exact actor frame indices."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

old, new = (Path(p).resolve() for p in sys.argv[1:])
out = Path(__file__).resolve().parents[3] / "AnimationLibrary/hand"
library = {m["id"]: m for m in json.loads((out / "list.json").read_text())}


def playlist(folder):
    offset = 0
    items = {}
    for code in folder.name.split("+"):
        frames = library[code]["frames"]
        items[code] = (offset, offset + frames)
        offset += frames
    assert offset == len(list(folder.glob("Key*.png")))
    return items


base = playlist(old)
current = playlist(new)
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    cmd = ["ffmpeg", "-y", "-loglevel", "error"]
    labels = []
    count = 0
    for code, (start, end) in base.items():
        if code not in current:
            continue
        aft = current[code][0]
        for i in range(end - start):
            for side, folder, first in [("a", old, start), ("b", new, aft)]:
                (root / f"{side}{count + i:04d}.png").symlink_to(
                    folder / f"Key{first + i:04d}.png"
                )
        labels.append((code, count, count + end - start - 1))
        count += end - start
    assert count > 0
    for side in ("a", "b"):
        cmd += [
            "-threads",
            "2",
            "-framerate",
            "30",
            "-i",
            str(root / (side + "%04d.png")),
        ]
    graph = "[0:v]crop=930:590:175:60[a];[1:v]crop=930:590:175:60[b];[a][b]hstack=inputs=2,pad=1860:740:0:72:color=0x07131c,drawbox=x=928:y=72:w=4:h=590:color=0x07131c:t=fill"

    def tag(text, x, y, size, color, when="1"):
        text = text.replace("'", "")
        return f",drawtext=fontfile=/usr/share/fonts/google-noto/NotoSans-Bold.ttf:text='{text}':x={x}:y={y}:fontsize={size}:fontcolor={color}:enable='{when}'"

    graph += tag("01    /    PREVIOUS", 32, 16, 29, "0xffb47b") + tag(
        "02    /    REVISED", 962, 16, 29, "0xbafa72"
    )
    graph += tag("UNREAL ENGINE 5.9     /     HALF SPEED", 1250, 683, 25, "0xb7ccdc")
    for k, start, end in labels:
        graph += tag(
            k + "     /     " + library[k]["name"],
            32,
            678,
            33,
            "white",
            f"between(n,{start},{end})",
        )
    video = out / "before-after.mp4"
    subprocess.run(
        cmd
        + [
            "-filter_complex",
            graph,
            "-an",
            "-c:v",
            "libx264",
            "-threads",
            "5",
            "-crf",
            "17",
            "-pix_fmt",
            "yuv420p",
            "-movflags",
            "+faststart",
            str(video),
        ],
        check=True,
    )
