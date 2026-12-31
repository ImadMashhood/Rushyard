"""Build a fresh portable ZIP and exercise its actual extracted contents."""
from pathlib import Path
import sys
import zipfile

def package(stage, archive, extracted):
    paths = {p.relative_to(stage).as_posix():p for p in stage.rglob("*") if p.is_file()
             and p.suffix.lower() not in {".pdb", ".ilk", ".log", ".dmp", ".pyc"}
             and "__pycache__" not in p.parts and "menumusic" not in (s.lower() for s in p.parts)}
    for name in ("Rushyard.exe", "Rushyard/Binaries/Win64/Rushyard.exe",
                 "Rushyard/Binaries/Win64/rushyard-link.exe", "SOMA/runtime/python.exe",
                 "SOMA/tools/field/scan.dll", "SOMA/tools/field/recover_step.dll",
                 "SOMA/art/Field/Controller/unified_pipeline.onnx", "START-HERE.txt"):
        if name not in paths or not paths[name].stat().st_size:
            raise RuntimeError(f"Missing {name}")
    if not any(k.lower().startswith("rushyard/content/paks/") and k.lower().endswith(".pak") for k in paths):
        raise RuntimeError("No cooked game content")
    if not any(k.startswith("Engine/") for k in paths):
        raise RuntimeError("Missing Unreal runtime")
    extracted.mkdir()
    with zipfile.ZipFile(archive, "x", zipfile.ZIP_DEFLATED, compresslevel=3) as z:
        for name, path in sorted(paths.items()):
            z.write(path, name)
    with zipfile.ZipFile(archive) as z:
        z.extractall(extracted)
    print("Extracted and CRC-checked", len(paths), "files")

if __name__ == "__main__":
    package(*map(Path, sys.argv[1:]))
