# Contact capture review

These tools reproduce four NVIDIA GEM-X measurements. They use the existing local tackle environment. No video is included here. Solver frames are zero-based and inclusive. Each actor has a separate crop and solve, so root positions at contact need alignment before use in a scene.

| Take | Frames | Hz | Actor order | Visual assessment |
| --- | --- | --- | --- | --- |
| dropkick | 138–195 | 50 | Kicker / recipient | A leading foot reaches the target near 165, the second follows around 168. The source has separated feet and different heights. A two-foot simultaneous strike needs an authored adjustment. The overlapping fall is unreliable by 180. |
| high_catch | 3486–3528 | 30000/1001 | Receiver / defender | Reach at 3507–3510, plant around 3516. Use the approach through the plant. Overlapping bodies make the final roll unreliable. |
| combined | 5329–5360 | 30000/1001 | Carrier / low / high | Low contact near 5345, another defender crowds the shoulders around 5350. The lead blocker hides the high tackler. Use this sequence to study timing and overlapping bodies only. |
| arm_sweep | 345–374 | ~22 | Charging player / corner opponent | Arm comes up at 347, reaches the other player near 352 and separates around 362. This is a corner charge. Ropes, body overlap and a tight crop make this a timing reference only. The two skeletons merge by 357. |

## Sources and credit

* [Dropkick – pro wrestling move](https://commons.wikimedia.org/wiki/File:Dropkick_-_pro_wrestling_move.webm), ROEwrestling, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). Local analysis uses selected frames, skeleton overlays and extracted joint coordinates.
* [Megan Bayne vs Allie Katch](https://commons.wikimedia.org/wiki/File:Megan_Bayne_vs_Allie_Katch.gif), House of Glory wrestling, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). Local analysis uses selected frames, skeleton overlays and extracted joint coordinates.
* [Army Football B-Roll 2](https://www.dvidshub.net/video/629070/army-football-b-roll-2), Carmine Cocchia and Richard Odell, West Point via DVIDS. The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement.

## Repeat the review

Use the local files shown here or obtain the original media from the source pages. Retain source frame rates and frame counts. The GIF uses variable delays, approximated by a nominal 22 Hz in the solver. Run from the repository root.

```bash
base="$HOME/.cache/rushyard-athlete"
out="$base/review_capture"
python="$base/tackle/v/bin/python"
mkdir -p "$out"
sha256sum "$out/dropkick.webm" "$out/1.gif" /tmp/rymotion/football/629070.mp4
"$python" tools/review_capture/extract_duo.py
"$python" tools/review_capture/high_catch.py
"$python" tools/review_capture/combined.py
"$python" tools/review_capture/arm_sweep.py
"$python" tools/review_capture/check_fits.py
```

Expected SHA-256 digests, in order

```
28896bc32222bc0c8f7ce8aed8df70d266b5669e3d43ae2cdb51ac843d93189c
0557ea2728f5d6938a706a2c56b91c4498c93330464933dcb3632820b6230d69
27d5d3e59b8463d8e1d991018f9c6d6580efed5c890592d0ecff5f15cee6f6f5
```

The shared solver reuses cached detector and feature arrays. Move the `<take>-<actor>-{kp,feat}.npy` files aside before changing that take's video, frame range, crop keys or detector. The output directory holds each take's NPZ and a `*_fit.jpg` audit sheet. Yellow is actor 0, cyan is actor 1 and pink is actor 2 where present.

* `xyz` holds [actor, frame, joint, xyz] coordinates for 77 SOMA joints, in camera space.
* `observed` follows the same axes with [x, y, confidence] from the detector at 1024 × 576.
* `K` contains estimated camera intrinsics. `ids` gives the source frames. `hit` is a visual reference frame. `boxes` stores the crop centers and sizes for each actor per frame.

## Sanity checks

The check projects 3D joints into the source camera, compares them against detector points with confidence above 0.4, and writes six views for each take. The table lists the share of points above that threshold for body joints and the median residual in pixels. Because the detector is an input to the 3D model, this measures internal agreement only. Use independent human labels to choose between capture methods.

| Take | Actor 0 coverage / residual | Actor 1 coverage / residual |
| --- | --- | --- |
| dropkick | 86% / 10.6 px | 84% / 7.5 px |
| high_catch | 84% / 6.6 px | 88% / 6.0 px |
| arm_sweep | 50% / 17.9 px | 31% / 18.0 px |

The combined sequence measured 61% / 8.9 px for the carrier, 64% / 7.7 px for the low defender and 75% / 8.8 px for the high defender. The carrier's 90th percentile residual was 56.7 px, with obvious tracking drift after 5350. Do not infer the relative positions of the participants from the model at impact.
