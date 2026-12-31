"""Reassemble the archived Houston 07 Blender scene locally using Python 3."""
from hashlib import sha256
from pathlib import Path
from tempfile import NamedTemporaryFile
import os
import shutil

ROOT = Path(__file__).resolve().parent
SCENE = ROOT / "Rushyard-Quarterback.blend"
EXPECTED = "981f6af11eaa492bac8edb5d8eb1712cd26b85c7f04f05813cf3ae7b56df19f0"


def digest(path):
    value = sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def main():
    if SCENE.exists():
        if digest(SCENE) != EXPECTED:
            raise SystemExit(f"Keep your local changes. Move {SCENE.name} before rebuilding.")
        print(f"Already verified {SCENE}")
        return

    with NamedTemporaryFile(dir=ROOT, delete=False) as output:
        temp = Path(output.name)
    try:
        with temp.open("wb") as output:
            for index in range(4):
                part = ROOT / "parts" / f"{SCENE.name}.{index:02d}"
                with part.open("rb") as stream:
                    shutil.copyfileobj(stream, output)
        if digest(temp) != EXPECTED:
            raise SystemExit("Checksum failed. Restore the four parts from Git and retry.")
        # Publish a fully verified file without replacing any concurrent local edits.
        os.link(temp, SCENE)
    finally:
        temp.unlink()
    print(f"Verified {SCENE}")


if __name__ == "__main__":
    main()
