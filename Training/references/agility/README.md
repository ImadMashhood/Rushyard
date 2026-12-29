# One-on-one footwork and dives

## What the game uses

The local running-back drills, quarterback drills and Army football footage provided seven single-player windows tracked with [NVIDIA GEM-X](https://github.com/NVlabs/GEM-X). Six passed review. The current game uses eighteen channels extracted from those windows for the trunk, neck, arms and legs. Gameplay controls travel, heading, takeoff, ball protection, slide and return to stance. Physics takes over on contact. See [running motion review](../../../docs/stride-dynamics.md) for test instructions and the limits of these recordings.

| Local take | Source frames at 29.97 fps | What I could see | Use |
| --- | --- | --- | --- |
| right | [RB drill](https://www.youtube.com/watch?v=Kf4UCoh5qvQ&t=288s) 8657–8687 | Back view. The athlete widens his stance, loads left and inclines to his right before the feet gather. | Frames 8661–8682 for the right cut. |
| left | [RB drill](https://www.youtube.com/watch?v=Kf4UCoh5qvQ&t=1586s) 47562–47597 | The partner stays in place. The runner loads, drops and accelerates to his left. Camera panning makes the on-screen hip position misleading. | Frames 47577–47597 for the left cut. |
| retreat | [QB drill](https://www.youtube.com/watch?v=PGhk3qIfV90&t=1865s) 55922–55954 | Short retreat with eyes and upper body downfield. | Frames 55922–55953 supply the back-step targets. A dropback is only a proxy for a ball carrier. |
| brake | [RB shuttle](https://www.youtube.com/watch?v=Kf4UCoh5qvQ&t=1095s) 32840–32875 | Feet reach ahead, hips drop, outside foot redirects. | Frames 32850–32874 inform braking. |
| plant | [RB shuttle](https://www.youtube.com/watch?v=Kf4UCoh5qvQ&t=1103s) 33078–33108 | Asymmetric knee compression, push and turn near the cone. | Frames 33084–33107 inform the dive plant. |
| layout | [Army football](https://www.dvidshub.net/video/629070/army-football-b-roll-2) 4215–4239 | Reach starts during the last stride. One knee trails bent before both legs extend. Another player overlaps near landing. | Frames 4217–4234 inform airborne flexion. Camera tracking was lost near the end. Only body-relative joint angles from the static-camera fallback are used. |
| low | [Army football](https://www.dvidshub.net/video/629070/army-football-b-roll-2) 3967–3984 | Two players overlap during the tackle and the tracked pelvis changes subject. | Excluded. |

Additional local frame checks included rightward exits at 9195–9230, 9445–9480, 47072–47112 and 33323–33358, leftward releases at 34037–34072 and 33829–33869, and quarterback setups at 56481–56516, 57115–57150, 57417–57462 and 57980–58110. They are repeated drill views in the same source videos. I did not treat them as independent game jukes or use slow replay timing for real-time movement.

The stored .npz files include 77-joint observations and reconstructed camera-space skeletons. The [sequence generator](../../../tools/motion/field_sequences.py) uses confidence over 0.38 and reprojection error under 17% of crop size to mark reliable observations. Gaps are interpolated. When fewer than three frames support an angle the model estimate supplies it. FieldSequenceData.h stores these channels at the original sampling rate. Runtime applies pose continuity, cleat constraints and physics afterward. See [capture.py](../../../tools/field/agility/capture.py) for the recordings. The earlier [17-sample angle bake](../../../tools/field/agility/bake.py) is historical.

## Direction and timing

- For a juke the runner checks momentum, moves briefly opposite the exit, pushes, then gathers. Left and right use distinct curves. A backward move cancels forward velocity instead of letting the old run continue. The ball arm stays protected.
- A dive uses the nearest 45° sector. From rest, the five absolute angles take 8, 11, 14, 17 and 20 simulation ticks to plant, followed by 29 ticks of flight at 60 Hz. Incoming speed in the dive direction adds reach. The 180° action turns before launching. Rearward actions are constructed pivots into a shared layout.
- [Research on 45°, 90° and 180° direction changes](https://www.tandfonline.com/doi/full/10.1080/02640414.2021.1948258) reports longer ground contact and slower movement for sharper turns. That informed the direction of the timing change. The exact tick counts and distances are game tuning.
- A runner landing short is down. The goal check comes before the unopposed landing. A missed defender must finish the slide and get up. A hit interrupts the move and uses the existing physical contact and balance test. There are no invulnerability frames.

## NFL highlight review list

I checked the titles and descriptions of these 30 official video pages. Each row gives a proposed review group and a movement to look for. I could not verify the video frames on those pages. Left and right are review assignments, and the dive angles are targets for comparison. The backward group mixes a true step-back listing with deceleration examples. Sideline catches, deflections and recoveries may have different takeoff angles or no pivot at all. These links do **not** establish five verified jukes in each direction or three verified dives per angle. No footage from these links was imported.

| Review group | Official footage | Look for |
| --- | --- | --- |
| Left cut | [Bijan Robinson](https://www.nfl.com/videos/bijan-robinson-cuts-back-to-move-chains-on-third-and-2) | short-yardage redirection |
| Left cut | [Justin Herbert](https://www.nfl.com/videos/justin-herbert-delivers-two-wicked-juke-moves-on-10-yard-scramble-vs-broncos) | two moves in one scramble |
| Left cut | [Josh Jacobs](https://www.nfl.com/videos/josh-jacobs-filthy-juke-leaves-rayshawn-jenkins-in-the-dust) | plant against a closing defender |
| Left cut | [Saquon Barkley](https://www.nfl.com/videos/saquon-barkley-s-wicked-juke-move-sparks-13-yard-run) | return to a sprint |
| Left cut | [Rashaad Penny](https://www.nfl.com/videos/rashaad-penny-cuts-back-for-quick-17-yard-dash) | cutback and acceleration |
| Right cut | [Derrick Gore](https://www.nfl.com/videos/derrick-gore-s-slick-jump-cut-sets-up-first-career-td) | jump cut near the goal |
| Right cut | [Benny Snell](https://www.nfl.com/videos/benny-snell-s-jump-cut-sets-up-a-wide-open-td-run) | gather and burst |
| Right cut | [Javonte Williams](https://www.nfl.com/videos/javonte-williams-nifty-jump-cut-sparks-17-yard-burst-to-the-outside) | outside acceleration |
| Right cut | [Latavius Murray](https://www.nfl.com/videos/latavius-murray-s-wicked-jump-cut-sparks-52-yard-run-up-middle) | vertical exit |
| Right cut | [Kenyan Drake](https://www.nfl.com/videos/kenyan-drake-flashes-his-jump-cut-mastery-on-18-yard-burst) | jump cut cadence |
| Back juke | [Christian Watson](https://www.nfl.com/videos/christian-watson-s-step-back-juke-results-in-a-fumble-negating-a-20-yard-gain) | step back with ball protection risk |
| Back juke | [Chase Brown](https://www.nfl.com/videos/brown-s-stop-skirt-and-scamper-ends-with-a-9-yard-goal-line-leap-for-the-td) | brake before leap |
| Back juke | [Hunter Renfrow](https://www.nfl.com/videos/hunter-renfrow-slams-on-brakes-to-cap-nifty-route-for-td-no-2) | route stop |
| Back juke | [Austin Ekeler](https://www.nfl.com/videos/ekeler-hits-the-turbo-and-the-brakes-on-20-yard-shifty-reception) | deceleration after catch |
| Back juke | [Mike Gesicki](https://www.nfl.com/videos/mike-gesicki-turns-sudden-jump-stop-into-massive-red-zone-hurdle) | jump stop before hurdle |
| 0° | [Derrick Henry](https://www.nfl.com/videos/derrick-henry-dives-over-goal-line-for-titans-first-td) | short goal-line dive |
| 0° | [Drew Sample](https://www.nfl.com/videos/drew-sample-dives-over-goal-line-for-bengals-first-td-of-game) | goal-line extension |
| 0° | [Marcus Mariota](https://www.nfl.com/videos/marcus-mariota-dives-over-goal-line-for-2-yard-td-264188) | two-yard dive |
| 45° | [Joe Mixon](https://www.nfl.com/videos/joe-mixon-lunges-at-pylon-for-diving-11-yard-td) | pylon approach |
| 45° | [Ryan Tannehill](https://www.nfl.com/videos/ryan-tannehill-makes-pylon-reach-of-2020-on-diving-td) | one-handed pylon extension |
| 45° | [Tyson Bagent](https://www.nfl.com/videos/tyson-bagent-channels-2020-taylor-heinicke-on-pylon-dive-td-run) | edge to pylon |
| 90° | [Adam Thielen](https://www.nfl.com/videos/thielen-makes-precise-diving-catch-along-sideline-269209) | sideline reach |
| 90° | [Van Jefferson](https://www.nfl.com/videos/van-jefferson-reels-in-diving-catch-at-sideline-for-21-yard-gain) | sideline catch |
| 90° | [Brandon Aiyuk](https://www.nfl.com/videos/brandon-aiyuk-goes-parallel-to-ground-for-epic-diving-catch-vs-patriots) | horizontal layout |
| 135° | [Chris Smith II](https://www.nfl.com/videos/chris-smith-ii-tracks-down-purdy-s-deflected-throw-for-diving-int-vs-49ers-qb) | deflection adjustment |
| 135° | [Shaquill Griffin](https://www.nfl.com/videos/shaquill-griffin-lays-out-for-stellar-diving-deflected-int) | interception reach |
| 135° | [Chris Olave](https://www.nfl.com/videos/olave-adjusts-to-underthrown-pass-for-falling-33-yard-catch) | underthrow adjustment, falling catch |
| 180° | [Keanu Neal](https://www.nfl.com/videos/replay-wipes-away-keanu-neal-s-unreal-diving-effort-on-could-be-fumble-recovery) | loose-ball attempt |
| 180° | [Joe Haden](https://www.nfl.com/videos/can-t-miss-play-joe-haden-dives-for-amazing-acrobatic-fumble-recovery) | fumble recovery |
| 180° | [Gunner Olszewski](https://www.nfl.com/videos/olszewski-dives-to-grab-pickett-s-ricocheting-pass-inside-1-yard-line) | ricochet recovery |

To verify an angle, compare the hips' forward axis **before** the plant with ground displacement through takeoff, using field markings to correct for camera movement. Reject clips that hide either foot, change camera mid-plant or confuse a pass adjustment with a full turn. Mirroring a clip does not add an independent example.

Army football B-roll 2, West Point, via DVIDS. The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement.
