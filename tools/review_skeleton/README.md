# Dropkick motion comparison

The movements in `KickCandidates.h` are adapted from [Dropkick – pro wrestling move](https://commons.wikimedia.org/wiki/File:Dropkick_-_pro_wrestling_move.webm) by [ROEwrestling](https://www.youtube.com/@BloodyJake), [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The adaptation estimates and filters body angles from frames 138–195 of the original 50 Hz clip. Keep the attribution with any distributed version of this motion. No source video or character likeness is included here.

## Comparison

RTMPose followed the visible joints of the kicker more closely in this clip. The error is the distance from a hand-labeled joint to the model's projected joint, in pixels at 640 × 360. Lower is better.

| Sample | Labels | RTMPose mean | NVIDIA GEM-X mean |
| --- | ---: | ---: | ---: |
| Approach through first boot contact, frames 138–167 | 52 | 5.43 | 7.71 |
| Recoil, frames 168–195 | 35 | 9.04 | 11.76 |
| Combined | 87 | 6.88 | 9.34 |

The 87 labels cover 12 frames. They include visible shoulders, elbows, wrists, hips, knees and ankles. The script assigns paired labels to the two available joints of that type by minimizing the total distance. A single visible label uses the closest side. This measures screen-space agreement and cannot measure depth, detect left-right swaps, or verify the final game animation. Occlusion and the approximate locations of joints under clothing introduce uncertainty.

The comparison uses the original 2D outputs from RTMPose and the reprojection of GEM-X's 3D result through its own camera. Each method has its own manual moving crop. The RTMPose crop rotates to accommodate the airborne silhouette. The score is computed before cleaning up the angles.

## Reading the two tracks

`KickRTM` and `KickGEM` have identical rows at 20 ms intervals. Index 0 is source frame 138. The right boot leads at 165, then both boots reach the opponent around 168. The source contact is lower and more staggered than the synchronized in-game strike. Use the approach to drive the fictional character and transfer control at the actual game contact. Rotation out of the image plane makes angles late in the fall unreliable.

* `Frame` is a zero-based source frame number.
* `TravelCm` and `HipRiseCm` are relative to the initial hips. Scale is estimated from a 186 cm character projected onto 220 pixels. Perspective and camera motion can bias both estimates.
* `Pitch` is backward trunk lean in degrees.
* `ThighL/R` are forward angles from vertical down in world space. `ShinL/R` are negative knee flexion.
* `ArmL/R` are forward angles from the local down axis of the torso. `ElbowL/R` are positive elbow flexion.
* `ToeL/R` are foot angles from the floor, positive up. RTMPose supplies the heel marker. GEM-X uses the ankle as a proxy. Ankle flexion is limited relative to the shin to control projection errors.

The export corrects short limb swaps, interpolates a few occluded joints and smooths the results. These are side-view controls in degrees. The raw projected positions are available for inspection by running the scripts below.

## Reproduce

Use the project's existing tackle environment with GEM-X, RTMPose-M HALPE26, ONNX Runtime, SciPy and Matplotlib installed. The [source WebM](https://upload.wikimedia.org/wikipedia/commons/7/7a/Dropkick_-_pro_wrestling_move.webm) belongs at `~/.cache/rushyard-athlete/review_capture/dropkick.webm` with SHA-256 `28896bc32222bc0c8f7ce8aed8df70d266b5669e3d43ae2cdb51ac843d93189c`.

Run from the project root.

```sh
PY="$HOME/.cache/rushyard-athlete/tackle/v/bin/python"
"$PY" tools/review_capture/extract_duo.py
"$PY" tools/review_skeleton/dropkick.py
"$PY" tools/review_skeleton/plot.py
```

The last two scripts write `KickCandidates.h` beside the script, plus `comparison.png`, `metrics.json`, individual joint residuals, CSV tracks and the raw 2D estimates in `~/.cache/rushyard-athlete/review_skeleton/`.
