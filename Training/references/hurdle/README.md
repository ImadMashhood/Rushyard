# Hurdle motion study

[View the annotated frames](HurdleStudy.jpg). Footage by FISUTV, [100 metres hurdles, Kazan 2013](https://commons.wikimedia.org/wiki/File:100_metres_hurdles.webm), [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). These frames are cropped and annotated. No audio is included. The estimated joint tracks in race.npz and derived curves in HurdleData.h use the same attribution. FISUTV has no affiliation with the game.

## What the measurements mean

GEM-X extracted 77 points per frame for 87 source frames at 25 fps. The sheet shows selected limb chains on 18 frames. Red points indicate low confidence or high projection error. Occlusion and depth estimation can introduce errors. The three rows follow one athlete through three successive clearances.

| Window | Sample near peak | Sample near touchdown |
| --- | --- | --- |
| 234–243 | 238 | 243 |
| 260–269 | 264 | 269 |
| 286–295 | 290 | 295 |

Each window spans nine intervals, or 0.36 seconds. The bake filters confidence and projection error, aligns the three windows and uses the median hip and knee angles. The game uses these lower-body curves as a starting point for a higher jump with 42 flight ticks, a tighter trailing leg and a tucked football. Which foot leads depends on stride phase. Contact can interrupt the move. There is no collision exemption.

The installed [ProtoMotions tracker files](https://github.com/NVlabs/ProtoMotions/tree/ad3be4df7d0841c30d2cb1e26d2a60262ce43b6d/data/motion_for_trackers) include stadium and sideways jumps in the SOMA examples. Neither supplies a football hurdle. [MotionBricks](https://github.com/NVlabs/motionbricks/blob/main/assets/motions/README.md) lists a separate obstacle jump as evaluation data. No MotionBricks motion was packaged. The existing SOMA and MuJoCo system receives the moving pose on actual impact.

## Reproduce

Run from the project root. Supply the original WebM as the first argument. Extraction uses the existing GPU setup. Baking from the saved track alone requires NumPy.

```bash
t="$HOME/.cache/rushyard-athlete/tackle"
PYTHONPATH="$t/GEM-X" "$t/v/bin/python" tools/field/agility/hurdle_capture.py "$source" "$work" "$t/GEM-X"
# After checking the new track, place race.npz in Training/references/hurdle.
"$t/v/bin/python" tools/field/agility/hurdle_bake.py "$source"
```
