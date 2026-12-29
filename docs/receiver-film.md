# Receiver and quarterback motion

The receiver uses **24 catch slots**. Eight directions each offer a grounded gather, a catch in stride and an airborne reach. Height stays continuous. Nine different recordings drive these slots, with some shared and mirrored between directions. The quarterback has four separate releases.

## Source footage

The archive holds 591 source frames. The tracker records 26 points per athlete, including heels and toes. Five newly tracked game sequences supply 221 of these frames.

| Source | Arrival frames, starting at zero | Motion |
| --- | --- | --- |
| [Army Football B-Roll 2](https://www.dvidshub.net/video/629070/army-football-b-roll-2), Carmine Cocchia and Richard Odell via DVIDS | 2868, 3508, 4226, 4984 | High grab, end-zone reception under pressure, forward layout and leaping interception |
| [125th Army-Navy Football Game Slowmotion B-Roll](https://www.dvidshub.net/video/947001/125th-army-navy-football-game-slowmotion-b-roll), Sgt. James Stanfield, U.S. Marine Corps via DVIDS | 5339 | Rear angle of a plant, gather and upfield turn |
| [Combine archive](https://www.youtube.com/watch?v=PGhk3qIfV90) | 14228, 14629, 59779, 122434 | Two gathers and two catches while moving |
| Same combine archive | 55982, 56564, 120170, 122215 | Four passing releases, with the distant final take supplying torso timing only |

The archive retains two additional overhead catches for comparison. Neither drives a live catch. Four reserved takes stay outside the generated data. The game uses 2× playback for the rear-angle slow-motion source. This is a retiming choice. The original capture speed is unknown.

## Review a catch

1. Read `art/MotionLab/ReceiverFilm.json`. For slot `i` from 0 through 23, look up `tracks[source[i]]`. The `mirrored[i]` flag tells you when to swap sides.
2. Read `frames[eventIndex]` for arrival. The absolute video frame is `first + eventIndex`. The native frame rate is `fps`. When present, `effectiveFps` sets how many source frames advance in a second of game time. Match arrival to frame 37 of the 60 Hz Unreal catch export.
3. Compare wrist and elbow height, body lean, weight transfer and foot pitch. Each point has x, y and confidence. The rear-angle take includes 14 hand-marked right glove positions and linear interpolation between them. The `correction.raw` field retains the original tracker estimates for both wrists. Hidden wrists carry zero confidence.
4. The last reliable source frame before a pile is marked `fitEnd`. The game fades the last usable sample into the follow-through. The footage measures projected motion. The game solves depth and reach against the actual ball path and arm lengths, prioritizing hand placement in the last 50 milliseconds.

## Reproduce the data

Run from the project root. The generator needs Python's standard library, `art/MotionLab/Tracking.zip` and `art/MotionLab/GameCatches.json`. It writes `ReceiverFilm.json` and `ReceiverFilmData.h`.

```sh
python3 -B tools/motion/hand/receiver_film.py
g++ -std=c++20 -O2 tools/receiver-film-test.cpp -o /tmp/receiver-film-test
/tmp/receiver-film-test
```

To retrack the five game sequences, use a Python environment with OpenCV, NumPy and ONNX Runtime and local source videos named `629070.mp4` and `947001.mp4`. Use the 1024×576 and 3840×2160 copies respectively. The first run downloads the checksum-verified RTMPose-M HALPE26 model if absent. Keep video and diagnostic images outside the repository.

```sh
python3 -B tools/motion/hand/receiver_track.py --film /path/to/source --preview /tmp/receiver-inspection
python3 -B tools/motion/hand/receiver_film.py
```

## Inspect grip in Unreal

Capture the development game with `-YardThrowsCheck -CatchGrid -FilmCatches`. Run the following with NumPy installed.

```sh
python3 -B tools/motion/posebench/grip_audit.py /path/to/Saved/Film --require-complete --check-poses
```

The audit reports missing exports separately from missed catches. It measures the nearest finger joint against an ellipsoid fitted to the football. Negative values indicate a joint inside that surface. The measurement omits glove thickness, laces and fingertip meshes. Rotation checks use the ball's long axis and ignore spiral roll.

The tuck correction begins after the gloves secure a normal catch. For part of the first half second it rotates each wrist and can move the displayed ball up to 3.5 cm within the grasp. The pass in flight and the catch decision are unchanged. In the 24 controlled takes, the largest measured finger-joint overlap after contact fell from 6.23 cm to 0.94 cm. The audit checks for excessive overlap, sudden changes of the ball axis and a distinct rise on all eight jumps. These are staged trials with controlled arrivals and catch rolls. A live pass can miss.
