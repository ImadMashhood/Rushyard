# Breakaway animation lab

Open [the standalone lab](../../../docs/animation-lab.html) or run `./Open\ Animation\ Lab.sh` from the project directory. The default comparison is the old over-the-shoulder grab alongside the current Unreal take. The [mobile reel](../../../docs/screenshots/Pro/Catches/CatchComparison.mp4) shows three direct Unreal captures.

The local viewer uses the project FBX with 21 tracked joints, two palm proxies and heel markers. Helmet, roll and finger weights are collapsed onto their nearest tracked parents. The ball position comes from the same rendered simulation tick, with approximate spin in the viewer. Torso warnings measure palm proximity to a spine segment. They cannot certify mesh clearance. The hip marker is a reference point. The glancing hit isolates the ball carrier. Timelines align on the event rather than on the snap.

## Takes

- A contains the reference measurements saved in reference.npz. The two straight-line movement tests were recorded after the first velocity residual change and before the foot support pass. The catch tests predate the placement change.
- B uses Kimodo on A with an empty prompt and 16 or 17 full-body keyframes over 2.5 seconds. The ball path stays fixed. The poses use the SOMA bind transformation, 30 Hz generation, motion correction, then 60 Hz rotation interpolation with the game skeleton's segment lengths.
- C replays the revised Unreal tests with the external controller disabled. The possession test requests a high lob during windup. In A the catch choice came after release. This demonstrates the combined change to placement and the catch.
- Live is the current build. SOMA and MuJoCo take over for securing the high lob and for the glancing hit.
- D uses an offline Kimodo pass on Live, limiting the additional rotations during ground contact and suppressing them on the throwing arm and near the catch or physics handoff. It does not modify the game. The warm-up clips use the same single-player test inputs, though AI contact can change the subsequent path.

## First review

The revised runtime measured both glove centers roughly 8.5 cm from the ball center at the over-the-shoulder catch. The prior take put the attacking hand 11 cm away and the free hand 134 cm away. On the revised high possession lob the ball center was at 1.985 m. The tracker reported a grounded knee at tick 30. The 106 fixed-roll practice trials passed, including 30 possession trials with knee contact at tick 30. These checks exercise reachable scripted throws. They do not estimate completion rates in live games.

A simple diagnostic measured the 95th percentile of the magnitude of position second differences over all tracked markers at 60 Hz. Smaller values mean fewer abrupt changes for that measurement. They do not guarantee natural motion.

| Movement | A in cm per frame squared | B in cm per frame squared |
| --- | ---: | ---: |
| Sprint stop | 3.73 | 2.83 |
| Reversal | 5.88 | 9.62 |
| Moving throw | 5.24 | 2.99 |
| Over shoulder | 5.18 | 6.81 |
| Possession | 4.87 | 4.81 |
| Juke and hit | 4.59 | 4.60 |

The mixed results are why the offline variants stay in the viewer. Check hand spacing, planted feet and helmet clearance visually before accepting a new clip.

## Reproduction

Run `tools/motion/posebench/rebuild.sh` from the staged game checkout to rerecord C and Live and regenerate B and D. Run `node tools/motion/posebench/check.cjs` to exercise the built HTML in local Chrome. The lab requires WebGL 2. The HTML embeds the data and has no server dependency.

On the development machine the local cache under ~/.cache/rushyard-athlete/tackle contains [Kimodo](https://github.com/nv-tlabs/kimodo/tree/e1c219c99b4b94ba48be1fb6a1cbc64ecee4c954), its MotionCorrection extension built against the training Python 3.12 environment, extra Python packages in kimlibs and [Kimodo-SOMA-RP-v1.2](https://huggingface.co/nvidia/Kimodo-SOMA-RP-v1.2) weights and license. The game and HTML do not bundle the model. The rebuild uses CUDA. To recreate the vertical comparison, save the original Aggressive.mp4, Possession.mp4 and RunAfterCatch.mp4 to a separate folder before running the raw catch reel. Then run compare.sh with that folder as its argument.

## Contact coverage

[Review the 360 contact frames](../../../docs/catch-coverage.html) by catch choice, footwork, angle and height. The grid uses one go route and a fixed ball flight for each target. It measures glove, helmet and chest marker distances at contact. It does not score transition quality or test the 7v7 catch controller.

Rebuild the report from the project root after packaging throwing practice.

```bash
RUSH_CONTACT=off "./Play Throwing Practice.sh" -YardThrowsCheck -CatchGrid -UseFixedTimeStep -FPS=60 -nullrhi -unattended -nosound -stdout -FullStdOutLogOutput > /tmp/rushyard-grid.log 2>&1
python3 tools/motion/posebench/coverage.py /tmp/rushyard-grid.log
```

## Receiver library

Run `./Open\ Catch\ Library.sh` or open [the 3D viewer](../../../docs/receivers.html). The [comparison reel](../../../docs/screenshots/Pro/Catches/ReceiverBank.mp4) plays the previous build above the new one at 40% speed. [ReceiverLibrary.glb](../../../docs/ReceiverLibrary.glb) contains the preview mesh and 360 named animations. A clip covers 82 samples at 60 Hz, with contact at sample 37 counting from zero. The viewer and GLB use 21 joints plus an approximate football orientation. The GLB converts field coordinates to Y-up. The Unreal rig still drives the hands, fingers, cleats and physics in the game.

The throwing drill uses a bank of distinct eleven-key tracks. The generator combines the local football stance library with new entries, directional shoulder turns, height-specific reaches, leg sequences, ball gathers and exits. It writes 21 pose channels and three extra controls for turn, glove spread and loading. Runtime sampling uses cubic interpolation with limited slopes. The trajectory determines the contact target. The game adjusts the arms to reach it. Possession hands off to SOMA when available.

Clips 1–120 are aggressive (Q), 121–240 possession (R), and 241–360 run after catch (E). Each group is ordered by eight directions clockwise from ahead, five increasing heights, then gather, lead step and open pivot. The clip index in logs is zero-based. A manual layout and the original showcase are separate. Automatic catches use the run-after-catch movement while preserving automatic catch odds. The ordinary route planner generates a subset of the available heights and directions. The viewer uses a scripted ball launcher so every track can be inspected. The full match controller is unchanged.

### Rebuild the library

Run `python3 tools/motion/hand/receiver_bank.py` before compiling and packaging the game. Test with `tools/receiver-bank-test.cpp` and `tools/pass-practice-test.cpp`. From the project root, use the following commands with the field environment installed to rerecord all 360 clips. Run the GLB export after rebuilding the viewer.

```bash
source tools/field/env.sh
output="$HOME/.cache/rushyard-athlete/transitions"
mkdir -p "$output"
bench=tools/motion/posebench
"./Play Throwing Practice.sh" -YardThrowsCheck -CatchGrid -ReceiverArchive -UseFixedTimeStep -FPS=60 -nullrhi -unattended -nosound -stdout -FullStdOutLogOutput > "$output/bank.log" 2>&1
node "$bench/mesh.mjs" "$output/athlete.js"
node_modules/.bin/esbuild "$bench/receivers.js" --bundle --minify --outfile="$output/receivers.js"
"$py" "$bench/receivers.py" "$output"
"$py" "$bench/coverage.py" "$output/bank.log"
"$py" "$bench/receiver_glb.py"
node "$bench/receiver-check.cjs"
node "$bench/check-glb.mjs"
```
