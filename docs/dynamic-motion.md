# Overlapping movement in Rushyard

[Watch the four controlled plays at half speed](screenshots/Pro/DynamicMotion.mp4). All four use the match solver. The starting positions, input timing and defender strength are staged so the same cases can be repeated.

## What happens to a throw under contact?

The throw has a deadline. The body can change direction while the wrist is still working toward release. A single defender can pull the quarterback off balance. A second defender, a hold older than 0.28 seconds or less than 14 percent balance closes the existing release window. A legal pass that has started stays live. This preserves the play rules and keeps animation frame rate out of the scoring decision.

Previously a legal throw during a wrap immediately cleared both the hold and its pose. The new [release state](../Unreal/Rushyard/Source/Rushyard/ReleaseContact.inl) keeps the original pair, pressure, direction, remaining balance and velocity separately. It also checks for a new collision during the windup. A direct hit can knock the passer down. A weaker one permits a recovery step. Contact fades out on the original pair even when a receiver catches the ball. A new tackle belongs to that receiver. The throw's target and flight time stay fixed.

The lower body can buckle while the pads twist away. The free hand can brace as the throwing hand finishes. The ball follows the solved palm through release. A receiver reaches with both arms, then draws the ball in as the torso and legs begin reacting to a hit.

## Why layer the motion this way?

* **Give each body region its own job.** [Epic's Lyra sample](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-in-lyra-sample-game-in-unreal-engine) combines full-body movement with upper-body actions. [Animation Slots](https://dev.epicgames.com/documentation/unreal-engine/animation-slots-in-unreal-engine?lang=en-US) shows how a per-bone mask can restrict actions. Rushyard already builds the pose in C++ on poseable meshes. The new masks decide which transitions affect legs, arms, trunk and fingers in that path.
* **Keep the stride clock running.** [Unreal sync groups](https://dev.epicgames.com/documentation/unreal-engine/animation-sync-groups-in-unreal-engine?lang=en-US) align shared foot events. [Stride warping](https://dev.epicgames.com/documentation/en-us/unreal-engine/pose-warping-in-unreal-engine) changes foot spacing with movement speed. Rushyard retains one distance-driven stride phase, uses opposite phases for the two legs, and adapts foot support during pivots and throws. Starting a catch does not rewind the gait.
* **Carry momentum across interruptions.** [David Bollo's GDC talk](https://www.gdcvault.com/play/1025331/Inertialization) describes preserving outgoing motion through a transition correction. [Epic's blend node guidance](https://dev.epicgames.com/documentation/unreal-engine/animation-blueprint-blend-nodes-in-unreal-engine) covers separate upper and lower passes and placement before final inverse kinematics. [The spring derivation](https://theorangeduck.com/page/spring-roll-call) explains decaying an offset over time. In Rushyard a new event starts from the current blended rotation and estimated angular velocity. A critically damped offset in rotation-vector space fades over roughly 52 to 150 milliseconds. The pelvis also retains vertical speed. The code resets history on a new setup, side switch or large position discontinuity, following the [velocity continuity caveats](https://theorangeduck.com/page/propagating-velocities-through-animation-systems).
* **Solve the endpoints last.** The cleat, opponent-pad and ball targets depend on where the blended torso ends up. The [pose solver](../Unreal/Rushyard/Source/Rushyard/PlayerMotion.cpp) calculates these after the main rotation pass. Soft angular-speed limits guard against a joint abruptly reversing near full extension. The final glove chain is rebuilt before sampling the football. Extreme targets can trade a few frames of reach for continuity.
* **Use motion matching where there is coverage.** [Epic's Game Animation Sample](https://dev.epicgames.com/documentation/unreal-engine/game-animation-sample-project-in-unreal-engine?lang=en-US) selects poses from a motion database using movement history and trajectory. This is a good candidate for future starts, stops and changes of direction once those examples are densely covered. It would still need the current paired-contact and hand-target logic for a defender arriving halfway through a throw.

## Scope

The mixer runs on all 14 athletes in normal games and in Motion Lab. It uses the existing learned impact response and authored joint targets. It adds no trained model or graphics-vendor dependency. The separately timed fourth-down showcase, locked replays and portrait view keep their authored poses. Head and finger detail are layered procedurally. The detached helmet prop stays attached to the existing swing cue.

## Reproduce the comparison

Run from the project root with the current Linux build.

```bash
g++ -O2 -std=c++20 tools/motion/release-test.cpp -o /tmp/yard-release
/tmp/yard-release
./"Play Rushyard.sh" -YardAudit -YardRawPoses -nullrhi -unattended -nosound -stdout -FullStdOutLogOutput > /tmp/yard-raw.log
./"Play Rushyard.sh" -YardAudit -nullrhi -unattended -nosound -stdout -FullStdOutLogOutput > /tmp/yard-mixed.log
python3 tools/motion/blend_check.py /tmp/yard-raw.log /tmp/yard-mixed.log
python3 tools/motion/air_check.py /tmp/yard-mixed.log --out /tmp/yard-air
tools/motion/blend-preview.sh
```

## Measured results

The [drill report](dynamic-motion-results.json) compares the same build with continuity corrections disabled and enabled. Both runs use the new passing and contact rules. The game event fields in all 2,574 lab samples match. Each of 18 drills has 143 poses, with 142 consecutive frame pairs per drill. For the featured athlete, each tick measures the largest rotation of the mesh root or one of 23 body joints relative to its parent, after the hand and foot corrections. The helmet prop and individual finger links are excluded.

| At 60 Hz | Corrections off | Corrections on |
| --- | ---: | ---: |
| Worst single step | 171.77° | 41.92° |
| 99th percentile | 43.66° | 31.10° |
| Steps above 45° | 23 | 0 |
| Total rotation across all measured joints | 167,324° | 165,484° |
| Worst step during a pressured pass | 85.33° | 41.92° |
| Worst step during a wrap escape | 171.77° | 29.28° |
| Worst step during a pocket slide | 15.92° | 19.06° |

The limits directly reduce the largest spikes. Some drills, including the pocket slide, have a larger peak after blending. These numbers describe continuity in the drill suite. They cannot establish realism or agreement with film. A small rotation of a parent joint can still move a hand far in world space.

All four heel and toe probes stayed at or above turf in the sampled poses. During a wrap escape, the peak height of the lowest probe fell from 50.5 to 19.5 cm, including airborne frames. In the standard right pass, the ball center stayed within 5 cm of the throwing palm during windup. The farther palm was 9.98 cm away on the first frame of possession. These checks use landmarks. They do not rule out sliding, mesh overlap or awkward contact at other angles. The [pass audit](dynamic-motion-air.json) records the thresholds.
