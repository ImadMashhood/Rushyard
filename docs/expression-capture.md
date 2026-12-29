# Captured movement in the Film Room

Use the [Film Room](film-room.md) to compare the source skeleton with the player after the game applies equipment, stance, foot placement and ball contact. The 41 expressions use 23 tracked athletes or takes across 1,947 distinct football video frames. The tracker processed 2,138 player frames because some shots show two athletes. The six kicking studies use lab recordings as motion references. Several actions can draw on the same play or on different athletes in one shot. The ball, gesture timing and player relationships come from gameplay.

| Film Room | What to check | Source and gameplay responsibilities |
| --- | --- | --- |
| [RY012–020 · Running flourishes](http://127.0.0.1:8764/#RY013/66/source) | Head and shoulder lead, the free arm and the supporting foot | The capture adds hip motion, shoulder rotation and a swing-leg accent. The active running gait controls ground contact. The carrying arm stays protected except during the three ball displays. |
| [RY042–052 and RY067–077 · Positive and disappointed reactions](http://127.0.0.1:8764/#RY067/68/source) | The athlete shifts support while gesturing and returns to stance | Local foot positions and changes in weight come from the source. A stationary player's cleat targets stay on their marks between steps. The targets fade as the athlete starts traveling. |
| [RY092–101 · Touchdowns](http://127.0.0.1:8764/#RY098/99/source) | The lead and partner take turns, with ball protection or release | Five routines have a separate partner track. Two use synchronized views of two players in the same shot. Other responders share a time-shifted or mirrored source. The game chooses player spacing, signaling and prop actions. |
| [RY142–145 · Kickoff, punt, field goal and extra point](http://127.0.0.1:8764/#RY143/124/source) | Plant, timing of the instep, opposite arm and follow-through | The kickoff and both place kicks use soccer balance and plant references. The punt uses a general kick study. The snap, hold, launch height and approach trajectory use football-specific logic. |
| [RY146–147 · Block and miss](http://127.0.0.1:8764/#RY146/94/source) | Low reach through a live deflection and landing after the high miss | Two football catch studies supply body motion around the reach. The game solves for glove placement and determines the actual outcome. The block demonstration places the other defenders deep to leave one visible rusher. |

## How to read the skeleton

The [source manifest](../art/MotionLab/Expressions.json) identifies each take with the source movie, absolute inclusive frame range, frame rate and SHA-256 digest of the tracked data. The viewer shows the 77 observed markers of the lead athlete in the original 1024×576 image coordinates. Confidence describes each image detection. A low-confidence wrist can be obscured by other players or cropped by the camera. Single-camera depth, self-occlusion and any slow motion already in the footage introduce additional uncertainty.

The offline generator uses a fitted body from [GEM-X](https://github.com/NVlabs/GEM-X). It removes the camera translation, preserves the shoulder turn relative to the hips, interpolates gaps when reliable observations bracket a joint and keeps the fitted pose for hidden limbs. The generator samples arm motion, torso direction, load transfer and cleat motion at 60 Hz. The engine interpolates those samples over each move’s clock. It retimes, mirrors and blends the gestures into the active pace, grip and heading. In particular, the spike, toss and emotional cues are game actions. Some source plays show a player coming out of a pile or returning to the field. Their labels describe the game response and make no claim about the player’s emotions in the source.

Seven lead performances use a separate filmed step for support because the lower body is cropped or there is no measurable step. See the optional `support` and `partner` entries. The source panel shows only the primary take. Special teams use a separate 21-joint overlay projected at 30 Hz from 120 Hz lab data. Its presence flag is always 1. These comparisons do not establish a percentage of pose accuracy.

## Football sources

- [Army Football B-Roll 2](https://www.dvidshub.net/video/629070/army-football-b-roll-2), Carmine Cocchia and Richard Odell, United States Military Academy at West Point.
- [125th Army Navy Football Game B-Roll](https://www.dvidshub.net/video/947000/125th-army-navy-football-game-b-roll) and [slow-motion footage](https://www.dvidshub.net/video/947001/125th-army-navy-football-game-slowmotion-b-roll), Sgt. James Stanfield.
- [125th Army Navy B-Roll Package](https://www.dvidshub.net/video/947542/125th-army-navy-b-roll-package), Staff Sgt. Ray Robinson III.
- [Army-Navy Game 2025](https://www.dvidshub.net/video/990457/army-navy-game-2025), John Martinez.

DVIDS public-domain footage, used without audio. The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement.

## Reproduce and check

Python 3.10 or newer with NumPy and SciPy can rebuild the source tracks. The first invocation downloads missing BVH files into `~/.cache/rushyard-athlete/expression` from the pinned [CMU conversion archive](https://github.com/una-dinosauria/cmu-mocap/tree/09a07f54f3bbb58797325f009282d0b2048a2871). Subsequent rebuilds can omit `--fetch`. Game builds use the generated headers directly and need neither Python nor the capture cache.

```sh
python3 -B tools/motion/expression_capture.py --fetch
g++ -std=c++20 -O2 tools/expression-capture-test.cpp -o /tmp/ry-expression-test
/tmp/ry-expression-test
g++ -std=c++20 -O2 tools/kick-motion-test.cpp -o /tmp/ry-kick-test
/tmp/ry-kick-test
```

To retrack the football takes, use a separate environment with GEM-X, its model weights and OpenCV installed. See [tracking notes](../Training/references/expression/README.md). Use an empty output folder and compare the observations before replacing the reviewed tracks.

```sh
PYTHONPATH="$GEM_X" python3 -B tools/motion/expression_track.py /path/to/silent/videos /path/to/output "$GEM_X"
```

For a fresh Unreal recording, run the following from the project directory, replacing the first argument with the folder that contains `011.bin` through `146.bin`. The cache check is optional.

```sh
python3 -B tools/motion/expression_check.py /path/to/controlled/Saved/Film \
  --cache "$HOME/.cache/rushyard-athlete/expression"
```

The portable tests check all 41 lead curves and 20 supporting roles, interpolation, endpoint continuity, leg motion, arm speed, strike placement and a clear block lane across both field sizes and all team combinations. The Unreal check verifies recording titles, source markers and gestures with six ball releases. It separately measures the actual captured joints, including the distance from the foot marker to the ball center at release and the wrist at the block. A marker is a point on the skeleton. The rendered glove and cleat extend beyond it. These checks can flag jumps, an off-camera deflection or a stuck pose. They cannot judge whether a celebration feels convincing.

## Kick reference credits

The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.

The generator uses the [Carnegie Mellon Graphics Lab recordings](https://mocap.cs.cmu.edu/) and Bruce Hahne's BVH conversions, indexed in the [archive notes](https://github.com/una-dinosauria/cmu-mocap/blob/09a07f54f3bbb58797325f009282d0b2048a2871/READMEFIRST.txt).
