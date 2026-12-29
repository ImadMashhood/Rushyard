# Contact and catch showdowns

[Watch the new ten-outcome reel](screenshots/Pro/Catches/ContactRework.mp4) · [Compare the two dropkick captures](screenshots/Pro/Catches/KickComparison.mp4) · [Check the joint overlays](screenshots/Pro/Catches/TrackedDropkick.png) · [Previous reel](screenshots/Pro/Catches/Showdowns.mp4)

Start **Play Throwing Practice.sh**. Before the snap, use **F3** for coverage, **F5** for zone help and **V** to switch sides. Snap with **Space** and use **1** to pass or **H** to hand off. **Tab** switches pursuers during a return.

When the two meters appear, tap **left click** or **RB** repeatedly. The game counts new presses. Each bar uses that player's ratings. A round ends when a meter fills or after 2.25 seconds. The higher bar wins, with ties going to the offense.

| Situation | Offense wins | Defense wins |
| --- | --- | --- |
| Head-on dropkick | Catch the leg and drive the defender down. This consumes the down. | Both boots hit the facemask and both players transfer to physics. |
| Clothesline | Reverse the hit into a dropkick. | A high arm sweep sends the carrier into a backward roll. |
| Moss | Secure the high ball, land, rise and punt. | Steal it, rise and punt, then return the interception. |
| Double Trouble | Win both checks to spring off the high defender, clear the slide and keep running. | Win both checks to land the high and low hits together. |

Double Trouble checks high first and low second. A split lands only the defender's winning hit. There is no post-play stomp. When both defenders win, the first qualifying arm or leg contact transfers all three bodies to the same MuJoCo simulation. Each has a separate landing and recovery. A split result simulates only the two who connect. Ordinary tackles retain their existing assist rules.

## Starting odds

Eligible crossing approaches have a 10% clothesline chance. A qualifying head-on dive has a 6.5% dropkick chance and a 3.5% clothesline chance. Two opposite approaches arriving together reserve a separate 20% slice of the same draw for Double Trouble. A contested high pass has a 15% Moss chance. Ordinary tackles and catches handle the rest.

The videos force each result in Unreal for review. Those frequencies do not represent ordinary play. The comparison runs the same scripted encounter twice. The first part shows game speed including the in-game slow motion. The replay shows the same frames at quarter speed.

## Motion and impact

Both kick variants use the same side view of [Dropkick – pro wrestling move](https://commons.wikimedia.org/wiki/File:Dropkick_-_pro_wrestling_move.webm) by ROEwrestling, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). We tracked, filtered and retargeted the approach. The source leads with one foot. Both game versions adjust the final extension to put the cleats on two points 13.6 cm apart on the current helmet. Include the credit with distributions.

RTMPose is the default. Add `-KickGEM` to a launcher for the NVIDIA GEM-X version. The Unreal rigs use the same target correction, impact rules and fall physics in both takes. The [tracking comparison](../tools/review_skeleton/README.md) measures labeled joints in the source camera before those adjustments. Each variant samples the 50 Hz take at 60 simulation ticks per second. The switch uses sole-to-mask distance, or the final strike tick if the target is unreachable.

For the high sweep, the distance check runs from the forearm to the helmet. For the slide it runs from the sliding leg to the runner’s shins. The scripted high and low checks have an 18-tick safety limit. The defender’s feet, carry arm and other constraints can change the final pose. The head-on counter retains the grip until the downward release. The two-person kick, reversal, sweep, slide, and counter enter physics at full weight. The worker keeps damping, neck support and joint limits during free flight. Landing control takes over independently on turf contact. The injured defender stays down after the counter.

The contested catch uses shoulder, elbow and knee tracks from [Army Football B-Roll 2](https://www.dvidshub.net/video/629070/army-football-b-roll-2), Carmine Cocchia and Richard Odell, West Point via DVIDS. The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement. The catch, follow-up punt and double escape still use staged movement so the winner can continue with possession. The sweep and double-hit approaches are authored. Tracking lost the athletes where their bodies overlapped. The spinebuster uses separate limb curves from the project's existing pivot study. Its original source rights need verification before distributing that motion.

## Reproduction

- [Capture notes and source list](../tools/review_capture/README.md) cover the four reference takes. Run `tools/field/agility/bake_showdowns.py` in the field environment with the local high-catch and pivot tracks to refresh the baked curves.
- Run `"./Play Throwing Practice.sh" -UseFixedTimeStep -FPS=60 -nullrhi -YardThrowsCheck -Covered -SignatureReel -stdout -FullStdOutLogOutput > /tmp/rushyard-impact.log 2>&1` and then `python3 tools/review_capture/check_impacts.py /tmp/rushyard-impact.log` to verify all ten results with the contact worker.
- The release checks cover both participants on the first simulation tick, the third player through tick 61, paired sole errors, down calls and live possession. A pass does not measure every possible approach or guarantee that every visible contact is clean.

## Throwing practice

A missed or tipped throw stays playable through its first bounce inside the field. The second ground contact ends the pass. A fumble has separate recovery rules. Any live return can draw a pursuit dive. Direct movement takes priority over automatic pursuit on the selected player.

## Local verification

The installed 720p throwing-practice build completed a 3,200-frame scripted scrimmage. The log included a change of pursuer, three interception pursuit dives, assisted contact, a live rebound, a loose-ball collision and a solo dive recovery with the hips back at 0.98 m at frame 180. This verifies the paths ran. It does not certify foot placement on every recovery.

After warm-up, the uncapped test averaged 108.3 fps overall, 147.7 during regular play, 90.6 during dives and 81.9 during collisions. The slowest frame took 39.7 ms. These are local offscreen measurements with a fixed 60 Hz simulation. The normal launcher limits the game to 60 fps.

In the scripted dropkick the final sole-center errors from the paired targets were 1.2 cm and 0.5 cm for RTMPose, 1.8 cm and 0.7 cm for GEM-X. Both entered physics on beat 34. The 7v7 kick and counter each advanced to the second down. The other eight outcomes were exercised in throwing practice.
