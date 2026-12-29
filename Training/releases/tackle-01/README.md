# One-on-one in Unreal

Open **Play One on One.sh** for the 20-yard drill or **Play Trained Tackle.sh** for the side-view experiment. Press **B** to restart in the other view. The drill starts when you move. A marker identifies each player you control.

| Action | Keyboard | Xbox |
| --- | --- | --- |
| Play / replay | B | B |
| Cycle runner, defender, both | Tab | Left bumper |
| Move selected player | WASD | Left stick |
| Juke left / back / right | Shift + A / S / D or Q / X / E | D-pad left / down / right |
| Spin as runner | Space with A or D | X with left stick |
| Hurdle in either role | Right click | D-pad up |
| Showdown | Tap left click | Tap RB |
| Swap hurdle and spin as runner | C | |
| Dive | Left click in either role | Left stick + right bumper |
| Turn the solo view | Move the mouse horizontally or vertically | Right stick |
| Both manual | WASD for runner, arrows for defender | Left stick for runner, right stick for defender |
| Retry | R | Y |
| Start without moving | Enter | A |
| Slow motion | T during the drill, Space in side view | |
| Exit | Esc | |

[Watch the three jukes and five dive angles](Footwork.mp4) · [Footage review and motion capture notes](../../references/agility/README.md)

**A** and **D** strafe. **S** backpedals. **W** and a side key together let the runner open into a diagonal sprint. Tap **A** or **D** with **W** held for a small course correction. Hold the combination to run diagonally. Opposite keys cancel on their axis. Hold **W + S** to brake, then release **W** to backpedal. Switching directly between forward and reverse also brakes through zero.

In solo play, move the mouse to aim and **left click** to dive in the direction the camera faces, even while strafing. The dive locks at the plant. A defender who misses has to get up. To attempt a standing tackle, run into the ball carrier without clicking. In both-manual mode, steer the runner’s dive with WASD. The defender uses the arrows with **Right Ctrl** to dive or **J / K / L** for left, back and right jukes.

**Right click** to hurdle in either role with the default layout. **C** swaps Space and right click as the runner. On defense either Space or right click hurdles. In both-manual mode, the defender jumps with **I**. Build speed first. The runner plants, lifts the lead knee, folds the trailing leg and lands into a stride. The launch follows momentum. A mistimed jump can still get tackled. [Watch the hurdle](Hurdle.mp4) or [see the annotated reference frames](../../references/hurdle/README.md).

**Chain a dive** by clicking left while airborne, between frames 5 and 46 of the hurdle. Chaining adds 25% to the normal launch speed at the same approach speed. It also adds 25% to the 65 cm hurdle clearance, for a target of 81.25 cm. Both players can miss. During a regular dive, Unreal steers the launch and the existing SOMA policy drives a separate airborne body. Joint targets blend the learned output with a two-arm reach. The resulting pose enters the two-player collision sweep.

**Showdown** can interrupt a defender’s launch. At takeoff, project the relative velocity of the dive and the runner. The shortest separation must be under 0.64 m over the next 0.04 to 0.47 seconds, with at least 9.5 m/s of closing speed and 2.8 m/s of opposing runner speed. Each qualifying dive gets one 10% roll. The prediction only chooses the contest. Normal dives still need actual contact.

**Tap the dive button** to fill your bar. Press left mouse or Xbox RB, releasing between taps. Both-manual uses left click for the runner and Right Ctrl for the defender. Each tap adds 7.2% plus 0.07 percentage points per rating point in security or tackling. The CPU waits 0.4 seconds and then taps three times per second. At 2.25 seconds the higher bar wins and ties go to the runner. A defender win gives the [dropkick](ImpactKick.mp4). Both athletes enter physics together as the boots reach the helmet or upper pads. A runner win gives the [catch and slam](CatchDrive.mp4). The runner catches the waist and drives straight through. On ground contact the defender is injured for the rest of this attempt and the play counts as a down. Both videos use scripted inputs to demonstrate the outcomes. See the [GEM-X reference and release notes](../../references/turn/README.md).

**Goal line**. The runner checks for a defender in the dive lane. A blocked dive leads with a shoulder and protects the ball. A clear dive extends both hands toward the line. Near the goal, the game checks the leading vertex of the rotating football and interpolates up to the first down contact. This drill assumes possession throughout and uses a simple sideline boundary. See [NFL Rule 11, Section 2](https://operations.nfl.com/media/tvglh0mx/2023-rulebook_final.pdf#page=48).

**Impact and recovery**. The player taking a big hit has twice the usual minimum delay before starting a get-up, subject to the same clearance and balance checks. A knee to the helmet marks the player who took the hit as injured. When both fall, the other player gets priority to stand once clear. A severe helmet fold under load or a failed dropkick can take the defender out of the attempt. The neck now has narrower joint limits and damping. Fast heel lift and projected forward rotation can trigger a close-up. When a hurdling athlete has turned far enough, the controller flexes the legs and can brace with the free arm. A successful landing needs three upright support samples. This is a conditional recovery aid and cannot guarantee a standing flip.

**Hit Stick** triggers automatically on a hard diving tackle. The runner must be coming toward the dive at 2.8 m/s or more along the impact line, the defender must be moving faster than 5 m/s, and their closing speed must reach 9.5 m/s. During the first 12 physics ticks after contact, the runner must reverse by at least 0.25 m/s along that line. The change must also equal or exceed the runner’s initial speed and 4 m/s. The test estimates momentum change per unit mass using hip travel. It applies no extra impulse. [Watch the hit](HitStick.mp4).

A successful dodge gets one 20% chance at slow motion, including a clean escape from a projected dive or a glancing defender glove that never takes hold. A glove brush requires six physics frames clear while the runner remains up. The camera runs once per encounter, including any secondary roll on the ground.

Other close-ups catch a fast knee to the chest or helmet, opposing face masks during a dive, and simulated elbows or knees that exceed their extension stop by 0.14 radians. Knee impacts require a closing component above 5.5 m/s at the point of contact. These are gameplay effects. They do not diagnose injuries.

The camera moves in and arcs around the two players. Time drops to 15% speed and eases back to normal over a 1.48-second shot. The physical simulation keeps its usual step size. The display interpolates between the solved body, ball and shirt positions. In a regular play, you can use **T** to slow the drill manually.

Press **D + Space** to plant the right foot and sweep the left shoulder back. **A + Space** mirrors the move. With no lateral input the game uses the current hip turn when it is strong enough, otherwise it turns away from the defender. A spin pressed during contact waits up to 0.9 seconds for recovery and expires if the runner stays tied up or goes down.

The runner attacks the far end zone. The defender tries to intercept the runner's path. In both-manual mode neither athlete has automatic steering. Physical contact still controls the bodies through the tackle. A touchdown, a tackle or going out ends the attempt. Press **R** or release and press a movement key to line up again.

**Tab** switches to a [camera behind the defender](defender.png) in solo defense. Movement follows the screen. **W** drives toward the oncoming runner. If the runner passes, turn the mouse to follow him. The camera keeps your heading until you move it. Both-manual mode shares the offensive view. See [camera and pursuit research](Pursuit.md).

[Watch a standing wrap, recovery and celebration](WrapRecovery.mp4). In live play the tackler normally gets up first. A player underneath waits until the weight and torso overlap clear for twelve ticks. The tackler can celebrate once upright. The previous side-view comparison keeps separate timing. Being ruled down ends the play even if the athlete gets up. The strongest impacts can leave a player limp. The passive comparison deliberately keeps the previous ending. The live drill requires 30 stable steps at 60 Hz and blends over 21 steps. Side-view comparisons retain the previous 60 stable steps and 18-step blend. A new instability restarts the count. Check the HUD timer in slow motion. During a live attempt a fallen defender can also return to pursuit after regaining balance.

In side view use **V** to change defender, **1** for the direct hit, **2** for the glancing hit, and **A/D** to steer before contact. Leave steering alone for a matched comparison. The default replay begins at +0.32 m.

[Packaged game checks](duel.json) use scripted movement inputs in the Unreal build. Run `python3 tools/field/tackle/check_duel.py` from the project root to repeat. They cover play outcomes, standing after a tackle, interrupted stability, handoff after a glancing hit and returning the defender to manual steering.

## Active ground response

Use **G** to compare the same trained defender with the new active landing and the earlier passive landing. The label at the top tells you which version is playing. **V** compares the selected trained version with the original fixed-arm defender. Try **1** followed by **Space** to watch the ball arm on the direct hit.

The new version keeps the pretrained SOMA controller running through ordinary ground contact. Its goals come from the posture at impact, the lower shoulder, the orientation of the body and the position of the hands and feet. A falling runner starts tucking the right arm. The defender can keep an existing hold until it stretches too far or fades out. It can last up to 0.45 seconds after the defender goes down and up to 0.23 seconds after both players are down. A runner who separates and regains balance can still recover into the running cycle.

The [motor checks](ground-motors.json) compare the trained defender with that same defender using the old landing. They replay two captured starts for 105 steps and stress-test an additional starting pose by scaling both incoming velocities. The reported wrist-to-chest distance averages the last 20 steps, using the simulated right wrist as a proxy for ball position. The zero-based down and last-grip ticks indicate physical contact timing. Each actor has its own motor strength based on the smoothed change in horizontal velocity. Extreme simulated hits can drop the joint gain to 4% and end active tracking. These are game tuning values. The velocity sweep uses synthetic speeds and does not validate an injury model.

The [Unreal checks](ground.json) run the new version for all eight offsets plus a clean miss. The old landing was re-run for the two featured tackles. The other comparison values come from the saved previous build. Both versions use the same learned wrap weights. The model was not retrained for this change. The newer playable checks above cover getting up after the tackle.

Run these checks from the project root after loading the field environment described below.

```bash
"$py" tools/field/tackle/check_motors.py
"$py" tools/field/tackle/check_ground.py
```

## Defender 01 before active landing

In the original side-view comparison, both players use the existing run cycles up to physical contact. The playable defender now plants and dives before an attempted tackle. A small learned controller adjusts the defender's arms, knees and torso over the frozen NVIDIA controller during the active physical response. It reads live body positions and time since contact. The solver, runner, grip limits, fall rules, camera and field stay the same. Only the one-on-one experiment uses these new weights.

## Earlier results with passive landing

[Packaged Unreal results](unreal.json) cover eight lateral starting offsets excluded from fitting. Each was run once per defender at the same approach speed and angle. First contact matched on every pair. A separate wide miss stayed a miss with both defenders.

| Measure | Original | Trained |
| --- | ---: | ---: |
| Runner down | 4/8 | 5/8 |
| Runner recovered | 4/8 | 3/8 |
| Mean forward travel through 0.50 s or down, whichever came first | 1.785 m | 1.734 m |
| Direct hit forward travel | 1.047 m | 1.200 m |

The +0.32 m runner recovered against the original and went down after 29 physics updates against the trained defender. In the direct hit the trained defender gave up more distance. The grip counter sums time across arms, so two hands can count twice. No scoring rule awards a tackle for gripping.

[Simulation diagnostics](simulation.json) cover 272 trials including calibration and final checks. On the eight withheld entries, mean hand distance to the nearest sampled body point during early contact fell from 53.5 to 45.7 cm. These points represent hips, torso and thighs. The pose error measures agreement with pooled film features in mixed units. It cannot establish frame accuracy or visual realism. The defender still sometimes reaches with just one arm and tips backward. A reliable two-arm wrap remains unproven.

## Film and training

Five sequences from the local copy of [Army Football B-Roll 2](https://www.dvidshub.net/video/629070/army-football-b-roll-2), Carmine Cocchia and Richard Odell, West Point via DVIDS. The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement.

[GEM-X](https://github.com/NVlabs/GEM-X/tree/4aef1452e5df171deff4f293c08e643eb450981e) estimated separate 77-joint tracks for the two players over 138 video frames. Only 52 distinct frames contributed after review and filtering. [Review weights](audit.json) show each side separately. A zero excludes that joint group as a target for that frame.

| Sequence | Source frames, zero-based | Use |
| --- | --- | --- |
| Sideline | 3496–3522 | Main wrap reference |
| Pocket | 3018–3058 | Early contact before the second defender obscures the shot |
| Chase | 5467–5487 | Missed grab, arm targets stop at 5471 |
| Rear | 2386–2417 | Partially obscured, limited arm information |
| High | 5312–5328 | Trunk only, static camera estimate |

The crops were adjusted after reviewing projected skeletons. Confidence, projection error and suspected identity overlap filter the targets. Single-camera depth and timing are estimates. The learner uses shared left/right regression with joint targets obtained from inverse kinematics. It prefers reliable samples two to four film frames ahead and otherwise uses the current target where visible. Five rounds of simulation tune six motor settings on eight other Unreal starts. The saved model has no video or GEM-X dependency during gameplay.

## Repeat locally

Use the project's existing field environment and packaged OneHit build. The extracted tracks and entry poses live in `Training/references/tackle`. These commands regenerate the weights and reports in this directory. Close the demo first to avoid competing for the GPU.

```bash
source tools/field/env.sh
export PYTHONPATH="$PWD/tools/field"
entries="$PWD/Training/references/tackle/entries"
# Optional refresh of starting poses from the game
# "$py" tools/field/tackle/entries.py "$entries"
"$py" tools/field/tackle/learn.py
"$py" tools/field/tackle/refine.py "$entries"
"$py" tools/field/tackle/compare.py
```

For fresh extraction use the original 1024×576 local video, the installed GEM-X environment and an empty output folder. Review the projected joints before replacing the five reference NPZs. The source video is separate from the release.

```bash
cache="$HOME/.cache/rushyard-athlete/tackle"
src=/tmp/rymotion/football/629070.mp4
work=$(mktemp -d)
PYTHONPATH="$cache/GEM-X" "$cache/v/bin/python" tools/field/tackle/extract.py "$src" "$work" "$cache/GEM-X"
"$cache/v/bin/python" tools/field/tackle/review.py "$src" "$work" "$work/review.jpg"
```


## Footwork checks

Run `python3 tools/field/agility/check.py` for 14 packaged Unreal cases. These check final hip displacement and direction, depth of the landing, return to stance, a defensive miss and a dive into live contact. The input test checks mouse dives in both roles, an unbound F key, Shift timing, held movement and the planted foot on both spins. These are scripted checks and do not measure how responsive the controls feel on a physical keyboard.

## Steering and recovery

The drill listens for key-down and key-up events independently for each movement key. A lost focus event releases held directions. On Linux the launcher prefers X11 through XWayland when available, with native Wayland as a fallback. This affects only the tackle drill, including one-on-one mode. Explicit SDL driver choices take precedence.

To diagnose a window-specific issue, run `./"Play One on One.sh" -YardWindowTest -stdout -FullStdOutLogOutput` from the project folder. In the game log, DuelDirection records input changes and DuelTrace records each simulation step. Add the direction values W=1, A=2, S=4 and D=8 for a combination. A held W+A should stay at 3 until a key is released.

During contact, the impact still determines the initial momentum. Releasing movement tells the runner to recover in place. Holding a direction gives the balance controller a new target while it steadies the body. In the drill, the motor target gradually rises from 2.6 to 6.6 over 0.84 seconds after separation. The simulated hips determine actual speed, which drives stride length and cadence. Normal control resumes after half a second of continuous balance and a 0.35-second pose blend. A new grip or loss of balance restarts the check. A light pad brush between two stationary, upright players does not start another tackle.

Run `python3 tools/field/tackle/check_steering.py` to exercise short taps, simultaneous keys, braking, direction changes and contact during jukes. The test checks the gameplay position and rendered hips at the sideline, and checks that releasing the keys stops the runner after a glancing hit.

## Rechecking the 1v1 update

From the project folder with the packaged build in place, run the following in Bash.

```bash
source tools/field/env.sh
"$py" tools/field/tackle/check_rig.py
"$py" tools/field/tackle/check_showdown.py
"$py" tools/field/tackle/check_hurdle.py
python3 tools/field/agility/check.py
```

The rig checks cover limb axes and pile order. The showdown suite tests knee strikes on either body, face direction and joint limits before running cases 31–44. Use `--solver-only` to skip launching Unreal. The hurdle checks include a late jump where the knee hits a helmet and a separate hard dive that reverses the runner. The agility suite checks direction, landing and both a missed and a successful defensive dive.
