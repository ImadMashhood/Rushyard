# Football motion audit, generations 6 through 9

[Open the film viewer](Skeletons.html) or use **Skeletons** on the [training dashboard](http://127.0.0.1:8787/). The viewer shows observed motion. The dashboard shows the simulation. The live Gen 5 running policy and its stride rewards are unchanged.

## Why the earlier comparisons were misleading

The archived library assigned a short CMU take to each of 18 drills. The agility group included basketball moves and backward walking. The ball group used football catches and gathering actions as substitutes for carrying, protecting, switching hands and handing off. Those takes lacked a tracked ball. The contact group included an elbow pull, weighted pushing and generic resistance. Even when a second person appeared in a take, the old matcher scored the controlled actor alone. This contributed 15% to the search objective for Gen 6–8. It could favor an isolated arm gesture during a bad play. The Gen 5 runner never used that term.

The current search gives those takes zero weight. Passing still depends on the football drill tests. The added measures only influence which changes to the controller the search tries to keep. The weights below are provisional engineering choices. They have not been validated against expert ratings.

| Drills | Additional search signal | Share |
| --- | --- | ---: |
| G6 Cut, Juke | Foot contact duration around one or two changes of direction. A completed stance needs a foot plant, a release and continued balance. | 5% |
| G6 Backpedal, Shuffle, Pivot, Spin | No matching football calibration yet. Use direction, speed, facing, rotation and balance as applicable. | 0% |
| G7 Carry, Protect | Control of the ball, distance to the torso and approximate position along the hip-to-shoulder axis. Protect samples the perturbation and recovery. | 8% |
| G7 Switch hands, Handoff | Both hands must approach the ball during the exchange window. A successful transfer and retained control by the expected player earn the remaining credit. | 8% |
| G8 Absorb | Solo perturbation and recovery. No second athlete or imitation score. | 0% |
| G8 Push, Grip, Pull | Contact with the opponent’s torso or hips. Grip and Pull also need the simulated grip across contact samples. | 8% |
| G8 Resist, Escape, Run through contact, Contest and G9 Break tackle, Fight for yards | Actual contact, support and balance twelve ticks later. A downed carrier loses this bonus. | 8% |
| G9 Wrap, High tackle, Low tackle, Dive, Pursuit, Power tackle, Open field | Opponent-relative reach near actual contact. Wrap checks the grip. Low tackles use legs. The main drill score handles whether the runner went down and yardage after first contact. | 8% |
| G9 Stiff arm | Forearm or hand contact at the opponent’s torso, arm extension, balance and no drop or knockdown. | 8% |

A single player’s pose cannot earn the paired bonus without a qualifying collision. Hands and feet are sampled at the 30 Hz control rate. Very short impacts between samples may be missed. The grip remains a simplified spring, the ball uses a constrained palm and the second player follows scripted commands. The live replay still draws the controlled athlete. Both players are shown for paired reference clips.

## What was measured

The active library contains **15 sequences, 475 source frames and 662 player poses**. Eight game sequences came from [Army Football B-Roll 2](https://www.dvidshub.net/video/629070/army-football-b-roll-2), by Carmine Cocchia and Richard Odell, United States Military Academy at West Point, via DVIDS. The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement. A review of the [125th Army Navy package](https://www.dvidshub.net/video/947542/125th-army-navy-b-roll-package) mostly showed stands and ceremonies in the samples. No tracks from it were used.

| Zero-based source frames | What the camera can establish | Use |
| --- | --- | --- |
| 2212–2294 | Sideline carry under the right arm. Twelve manually marked ball centers, eleven with both hips and shoulders above the confidence cutoff. | Broad tuck-height calibration |
| 3942–3960 | Runner changes direction before a blocker crosses the view. | Review |
| 5295–5314 | Handoff sequence, with the exchange partly hidden by the line. The lower bodies are masked. | Review |
| 2384–2411 | Defender closes on a passer from behind. Far arm obscured. | Review |
| 4984–5023 | Two athletes engage away from an interception. | Review |
| 2119–2152 | Low reach and escape. A secure hold cannot be verified. | Review |
| 3018–3069 | Takedown involving two defenders. Track the passer and near defender only. Approximate helmet markers at ten frames. | Review |
| 4788–4800 | Diving challenge on an incomplete pass. | Review |

The remaining seven sequences use the existing football combine [shuttle measurements](../../../art/MotionLab/ShuttleCuts.csv) and [tracks](../../../art/MotionLab/ShuttleTracks.zip). Each clip includes the plant and release with surrounding frames. The 10th–90th percentile of the seven observed intervals is approximately 0.120–0.247 seconds. The 10th–90th percentile of ball height on the projected torso axis is 0.404–0.596 where hips are zero and shoulders are one. This single runner provides a weak cue. Camera foreshortening, slow motion and pads limit the interpretation. No game-edit timings are used as real-world velocities or impact forces.

Each track uses 26 HALPE landmarks from RTMPose, including wrist, heel and two toe estimates per side. Game footage has manually keyed crops per actor with interpolated crop boundaries. The estimator runs independently on every frame. A wrist is a rough hand location. The head estimate does not determine helmet orientation. Ball diamonds and helmet rings are sparse manual marks. Missing ball positions are never filled for scoring. The viewer hides estimates below 0.40 by default and flags coincident paired estimates within four thumbnail units. These are confidence heuristics. In the two-defender clip, 17 corresponding landmark pairs passed the initial confidence filter yet nearly coincided. Neither this check nor the duplicate-pose regression establishes ground truth identity.

## Research and acceptance criteria

[GRAZE and TackleNet](https://github.com/kddresearch/TackleStudy_CVSports_GRAZE) separate finding the first point of contact from following players through a tackle. Their repository describes a benchmark of 738 practice clips. No TackleNet clips or GRAZE weights are included here. [Huang and colleagues, CVPR 2024](https://openaccess.thecvf.com/content/CVPR2024/papers/Huang_Closely_Interactive_Human_Reconstruction_with_Proxemics_and_Physics-Guided_Adaption_CVPR_2024_paper.pdf) describe the depth and occlusion problems in single-view paired reconstruction. We mark uncertain windows for review and use the physics engine for collision and possession.

Before expanding direct film rewards, collect independent views of successful and failed exchanges, high and low wraps, clean misses and recoveries. Label first contact, actual grip, release, ground contact and possession with player IDs. Check foot visibility and manually audit identity across every overlap. Split evaluation by play and athlete. Compare each proposed term with the same controller and starting conditions without that term, tracking completion, yards after contact, possession, slips and recovery. More realistic motion needs a held-out review. No frame-accuracy percentage follows from these tracks.

## Rebuilding and checking

The project stores the measurements. Re-extraction requires a local silent 1024 × 576, 30000/1001 fps copy of the DVIDS video named 629070.mp4 with the original frame order, OpenCV, NumPy and ONNX Runtime. The analyzed local video stream in its MP4 container had SHA-256 27d5d3e59b8463d8e1d991018f9c6d6580efed5c890592d0ecff5f15cee6f6f5. Remuxing can change the file hash. The model checksum is pinned in tools/motion/track_feet.py.

From the project root, run `python tools/motion/football_tracks.py /path/to/film` only to re-extract. Run `python Training/film_viewer.py` to rebuild the self-contained viewer from football.json. In the training environment, run `python -m unittest test_lab test_sprint test_pace test_football_evidence` and `node test_sprint_view.cjs` from Training. The optional read-only GPU check `python verify_football.py runs/gen5-02` exercises all 28 drills with two lanes each and zero initial corrections. It verifies mechanics and scoring arithmetic. It does not train the next generations or certify skill.

## Archived material

The data used in the archived library was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217. The local BVH files come from the [Bruce Hahne conversion mirror](https://github.com/una-dinosauria/cmu-mocap) of the [CMU Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/). Do not sell these raw or converted captures directly. Keep this material with the training tools. Running skill_drawings.py rebuilds Legacy.html, index.json and skeletons.npz for offline comparisons. It cannot replace the football viewer.
