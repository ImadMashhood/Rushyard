# Football motion on grass

These 369 frames are measurements of individual athletes in [Army Football B-Roll 2](https://www.dvidshub.net/video/629070/army-football-b-roll-2) by Carmine Cocchia and Richard Odell, United States Military Academy at West Point, via DVIDS. The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement. The local review shows selected frames with the joint observations drawn over the originals. There is no audio.

| Shot | Frames tracked at 30000/1001 fps | Runtime use |
|---|---|---|
| Carry | 2070–2294 | Two strides, 2087–2125 and 2125–2168. Shoulder counter-rotation and arm drive follow foot phase. Occlusion in 2137–2147 is bridged. |
| Contested reception | 2848–2888 | Torso inclination and compression around contact from 2852–2884, weighted by pressure. |
| Block | 3696–3732 | Trunk motion from 3696–3722. Hands are obscured and excluded. |
| Get up | 5098–5163 | Arm support and knee load modulate the controller target. The player first rolls toward the available support side. |

Each NPZ has 77-joint image observations, 3D estimates, camera intrinsics, source frame IDs and crop boxes. Single-view depth, hidden limbs and the original playback rate during broadcast replays are uncertain. The game resamples the tracks around contact and foot support. These files do not establish 3D accuracy. The viewer displays the original 2D observations. Orange marks low confidence. The generator interpolates unreliable samples and removes unusable wrist measurements.

Use [field_capture.py](../../../tools/film-room/field_capture.py) with the same silent 1024×576 source identified at the top of the script, an empty work directory and a local [GEM-X checkout](https://github.com/NVlabs/GEM-X). Review the tracks before replacing the four NPZs here. Run [pad_capture.py](../../../tools/motion/pad_capture.py) with NumPy to regenerate the game and recovery tables. Only extraction uses the GPU estimator.
