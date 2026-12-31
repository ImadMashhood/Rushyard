# Houston 07 quarterback

This is the complete player from before the photo reconstruction experiments. The scene includes the original uniform, helmet, cleats, football, 79-bone rig and pass animation. Textures are packed into the scene.

The archived Blender file is stored in four binary parts. From this directory, run the following command with Python 3.8 or later.

```sh
python assemble.py
```

On Windows, you can also use `py assemble.py`. The script verifies the SHA-256 checksum before creating `Rushyard-Quarterback.blend`. It leaves any existing scene untouched. Save edited versions under a new name.

Open the scene in Blender 4.3.2 and press Space to play frames 11–70 at 60 fps. Frame 40 shows the step and frame 51 shows the release. Disable the preview range to inspect the standing pose at frame 1.

This is the editable Blender source. The Unreal game uses separately imported assets.
