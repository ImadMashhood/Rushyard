# Running motion review

## Current match and Film Room

Open the [drive, cut and stop sequence](http://127.0.0.1:8764/#RY148) or [compare the two cuts](http://127.0.0.1:8764/#RY006/49/RY007). These are Unreal performances combining measured pose targets, a game-controlled path and procedural contact constraints. The combined running sequence is a test scenario. Its individual sources change during playback.

The [consecutive motion bank](../art/MotionLab/FieldSequences.json) has 23 sequences containing 103 complete strides and 1,389 source samples including interpolation margins. A sequence spans at least three consecutive strides, with both feet observed on alternating contacts. Each record has its original frame rate and support frame coordinates. The sprint data retain the two arms and two legs on one clock. Stance length follows player travel. The swing foot, knee, elbow, shoulder, neck and trunk use measured timing. Apparent changes in shoulder and hip width are bounded cues for rotation. A single side view cannot resolve all the 3D rotations.

[FieldSequence.h](../Unreal/Rushyard/Source/Rushyard/FieldSequence.h) searches those tracks during left support using cadence, target lean and the ending pose of the limbs. It favors continuing the take, then fades differences into a compatible take during the next stride. It is a small C++ pose search specific to the existing poseable mesh. The Epic Pose Search plugin and trained inference are outside this layer.

The direction changes use [GEM-X tracks](../Training/references/agility/README.md). Eighteen channels describe torso and neck angles and the two arm and leg chains. The left and right cut clocks use 40 and 42 ticks at 60 Hz. A braking shuttle contributes during deceleration. The step-back still uses a quarterback retreat as a proxy. The spin uses a procedural 38–44 tick turn and three support transfers. The layout starts with a shuttle plant and partial diving reach. When the simulation worker is connected, it carries the dive through ground contact and the rise, using [hand brace and knee measurements](../tools/field/rise_track.py) from DVIDS 629070, frames 5098–5163. The offline fallback uses an authored landing and rise. Hurdles use [attributed track-and-field measurements](../Training/references/hurdle/README.md) retimed to a higher in-game clearance. A source tag gives a contributing take and nearest frame on that clock. The blend value is the input to a body layer. It does not certify a percentage match to the source.

The final leg solver uses a world-space plant at the ball of the foot, a release period and swing clearance. Player speed, steering and the support side affect where it sets the next step. During an ordinary sprint, the measured foot sweep has priority. On evasion, a three-step schedule replaces the ordinary running phase.

### Reproduce and check

Run from the project root. Regeneration needs Python with NumPy. The compiled header travels with the game source.

```sh
python3 tools/motion/field_sequences.py
clang++ -std=c++20 -O2 -fsanitize=address,undefined tools/field-sequence-test.cpp -o /tmp/field-sequence-test
/tmp/field-sequence-test
python3 tools/motion/sequence_check.py --check --clips 2 3 4 6 7 8 9 10 11 148
```

The C++ test checks finite data, fractional endpoints, splice continuity, stance preservation and alternating support. The capture check measures horizontal toe-marker displacement from the first sample of each interval containing at least three observations. It reports a low toe (below 5.5 cm) separately from a tagged stance. A low toe can still be swinging, and a tagged stance can be physically unreachable. The dive report uses the recorded solver weight above 0.5 and tracks pelvis height, speed and any retreat from the furthest point. The 25-frame difference is a fixed-lag comparison for RY002. A larger value alone cannot establish more realistic motion.

Use `--check` for instrumented Unreal captures. It verifies cited frames against the generated manifest, checks for multiple sequences in RY002 and detects lost support windows and tagged stance drift above 5 cm in the cut, spin, hurdle and sprint tests. It flags pivot entries exceeding 24 m/s at the toes, dive arm rotations above 65° per tick and pelvis speed above 12 m/s. These thresholds are regression checks for the fixed scenarios. To compare an older release with no stance tags, pass its folder as the first argument and omit `--check`. Use `--verbose` to review individual contacts.

## Earlier variation layer

The original sprint variation remains underneath the measured sequences. The animation clock advances with distance traveled. Each player blends six groups of tracked strides in a staggered sequence, with a slower seven-stride effort cycle. Stride length varies by up to 3% at full speed. Neither the gameplay velocity nor the game's random number stream changes.

During a start, the athlete rises out of the drive over the first 12 meters. A hard stop reloads the next start. The support foot keeps its original ground sweep and pin. Changes to ankle reach, heel lift and shoe pitch occur in flight. At the top of the body the pelvis turns against the pads, the elbow follows the shoulder, and the hand and collarbone react to arm swing. The free arm narrows near a threat and the ball-side arm retains its existing tuck. In a cut, forward lean blends through the plant instead of switching sign in a single frame.

## Evidence and limits

The existing base gaits in [FieldGaits.json](../art/MotionLab/FieldGaits.json) use 35 accepted cycles. The local side views of [Quinshon Judkins](https://www.nfl.com/videos/quinshon-judkins-runs-40-yard-dash-at-2025-combine), [RJ Harvey](https://www.nfl.com/videos/rj-harvey-runs-40-yard-dash-at-2025-combine), [Tez Johnson](https://www.nfl.com/videos/tez-johnson-runs-40-yard-dash-at-2025-combine) and [TreVeyon Henderson](https://www.nfl.com/videos/treveyon-henderson-runs-40-yard-dash-at-2025-combine) show the transition from a low drive to an upright sprint. Watch the first ten yards and the final ten separately.

The new variation layer uses 452 accepted leg cycles from [the tracked sprint archive](../art/MotionLab/Tracking.zip). It excludes windows starting at frame 43179 or later for independent benchmarking. The [generator](../tools/motion/stride_variants.py) groups cycles by period and upper-arm range, then compares each group to the pooled median at 24 points in the stride. The side views inform forward reach and sagittal angles. Hip rotation, sideways balance, breathing and shoulder width are authored adjustments. These figures describe inputs and control targets. Visual accuracy in a rendered match needs separate review.

For further visual comparison, watch [Jeremiyah Love's start and sprint](https://www.nfl.com/videos/jeremiyah-love-runs-official-4-36-second-40-yard-dash-at-2026-combine) and [Jahmyr Gibbs running in pads](https://www.nfl.com/videos/jahmyr-gibbs-hits-turbo-on-42-yard-run-vs-bears). These two links are review references only.

## Reproduction

From the project root with Python and NumPy, regenerate the profile header and check phase continuity, arm range and stance invariants.

```sh
python3 tools/motion/stride_variants.py
g++ -std=c++20 -O2 tools/stride-dynamics-test.cpp -o /tmp/stride-dynamics
/tmp/stride-dynamics
```

With a rebuilt development game, use the existing gait reel for three 210-frame takes. It writes new BGRA frames into the game's Saved/RunReview folder. Move any previous reel aside before recording.

```sh
./Play\ Rushyard.sh -YardThrowsCheck -SeriesCheck -GaitReel -UseFixedTimeStep -FPS=60
```

Compare the receiver on the first take, the handoff and change of direction on the second, and pursuit on the third. For a long sprint compare the same toe plant over several cycles at normal speed before stepping frame by frame. Check for foot drift under load, a sharp chest snap in a turn, or a wrist crossing the facemask.
