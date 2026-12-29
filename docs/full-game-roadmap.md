# Rushyard full-game roadmap

**Implementation status.** Phases 1 through 7 and airborne pass dives are in the playable build. Checkboxes indicate implemented features. The test cases in each section also guide continued playtesting. See the [controls and test command](../README.md). Keep the current 7v7 game as the foundation and the narrower 8v8 field as the alternate. Both should share the same movement, contact, play rules and controls.

Keep the field view clean. Keep automatic catch attempts, optional single-press catch choices and ratings-based contests. Keep full control instructions in the pause menu. Only qualifying Hit Stick dives can trigger the circular X contest. Contested catches and ordinary tackles resolve automatically.

## 1. Fix the problems that interrupt a play

| Priority | Playtest observation | What should happen | How to check it |
| ---|---|---|---|
| First | Players sometimes get stuck repeating recovery after colliding. | Each player can settle, get up and return to play independently. A new impact can interrupt a recovery. Continuous contact with the same body should not restart the same recovery every frame. | Reproduce a three-player pile, a second hit during recovery and a collision at the sideline. Record who is touching whom, time in recovery and why each transition happened. Verify everyone eventually regains control or stays down for a valid reason. |
| First | A runner who takes a knee impact can snap or glide back into a sprint. | Keep the actual speed, direction and planted foot through the handoff from physics to running. Use a brace or corrective step and accelerate back into stride. | Compare a glancing knee, a heavy knee and an interrupted recovery at normal speed and in slow motion. Watch heel and toe movement against the turf. |
| First | Players plant both legs and lever their whole torso upright. | Choose a get-up based on where the player landed. Roll from the back, push from the chest, brace from the side or rise through one knee. Wait until a player on top has moved. | Test face down, face up, on either side and pinned. The head and hips should follow the supporting hand, knee and foot. Stagger recovery according to impact and position. |
| High | Tackles feel too automatic. | A defender can miss, brush the runner, hold on while being dragged, lose the grip, finish a solo tackle or get help. A runner who stays up must still absorb the hit. | Compare the same runner against a square wrap, an arm tackle from behind, a sideways hit and a second defender arriving late. Check that both breaks and clean stops are possible. |
| High | Lower-body running looks good. Torso, shoulders and arms feel stiff. | Preserve the leg work. Layer chest rotation, shoulder counter-swing, head tracking, lean, ball protection and free-arm movement over the stride. Vary them with pace, direction, fatigue and pressure. | View the same sprint from the front, side and rear with and without the ball. Check both carry hands, cuts, acceleration and deceleration. |
| High | The boundary stops the action too abruptly. | A player can run, stumble, slide or get knocked across the sideline. Record the out-of-bounds spot once, then let momentum and contact carry bodies into the runoff area. | Sprint out, dive out, get shoved out and land near the pylon. Late movement cannot change the spot or award points. |

**First playable pass.** The opening playbook includes 12 offensive and eight defensive calls. Coverage and pressure are separate pages. The break is skippable, and the snap always needs a fresh button press. Post-play presentation uses five positive and five disappointed poses with timing and intensity variations. The larger animation collections remain separate work.

**Tackle balance.** Track grip quality, closing speed, angle, leverage, runner balance, strength, momentum and help from teammates. Measure attempts, misses, broken tackles, assisted stops and yards after contact separately. Pick a balance target after playtesting. Avoid deciding every collision with one fixed escape percentage.

## 2. Give each down a beginning and an ending

**Play selection → huddle and break → line up → pre-snap movement → hut → live play → whistle and reactions → next call.**

- [x] Let the player pick a play before lining up. Confirming a play brings the team to the line. Require a separate snap input. Keep that input from spilling into a spin, throw or menu selection.
- [x] While choosing, show the offensive and defensive huddles, field-level warmups, crowd reactions, sideline activity and wide shots of the stadium. Keep play diagrams readable and make camera cuts skippable.
- [x] Show a compact stats bar during decisions and between downs. Include score, down, distance, spot and drive progress. For a highlighted player, compare position-relevant ratings and current-game production. Keep it off the live field.
- [x] Let user-controlled defenders move and switch assignments before the snap. Keep their chosen position when the ball is snapped. Stop pre-snap movement at the line without throwing a flag.
- [x] Give the CPU quarterback a progression and a time limit. Look for an open receiver, then a checkdown. If coverage holds, tuck the ball and take an available running lane. Pressure can force an earlier decision. Avoid an automatic throw or a guaranteed escape.
- [x] At the whistle, let players finish their momentum, free themselves from piles, react and regroup. Include off-ball players on both teams. A routine gain should feel different from a fourth-down stop.

## 3. Build a playbook with folders and pages

Use a few pages of diagram cards per major category. Show the formation, routes, blocking direction, primary read and alternate options. Make it easy to flip a play, return to the previous folder and call a favorite quickly. The playable book has 56 offensive and 16 defensive calls across seven formations. The table describes the design targets. Punts and field goals use direct playbook shortcuts. Touchdowns open a conversion choice.

| Folder | Candidate plays |
|---|---|
| Runs | Inside zone, outside zone, sweep, counter, draw, QB keeper, read option |
| Quick passes | Slants, stick, spacing, speed outs, hitch, quick cross |
| Intermediate passes | Mesh, levels, dagger, flood, curl-flat, drive |
| Deep throws | Four verticals with the back releasing, post-wheel, deep cross, double move, corner-post, Hail Mary |
| Screens and play action | Running back screen, tunnel screen, bubble screen, bootleg, rollout, play-action shot |
| Trick plays | Reverse, double reverse, flea flicker, halfback pass, receiver pass, hook and lateral |
| Situational offense | Short yardage, goal line, backed up, sideline clock management, two-point try |
| Coverage | Man, man with deep help, two-deep zone, three-deep zone, underneath zone, QB spy, edge contain |
| Blitzes | Inside linebacker rush, edge overload, delayed blitz, corner blitz, safety blitz, zone blitz |
| Special teams | Kickoff and return, punt and return, field goal and block. Consider fakes after the basic kicks work. |

Every card needs a job for every player. In 8v8, assign the extra center and deep defender explicitly. Verify each call from both sides of the field, near either sideline and in the red zone. Blitzes should leave a readable coverage tradeoff.

## 4. Improve the ball, catches and turnovers

- [x] **Ball physics.** Account for the football's shape, spin, orientation, impact speed and turf friction. A tip-first impact can kick sideways. A broadside impact can skip, wobble, roll and settle. Stop long tip-spins and dead-looking rebounds. Test throws, deflections, fumbles, punts and kickoffs separately.
- [x] **Live-ball rules.** A tipped pass stays catchable until it hits the turf. The first ground hit ends an incomplete forward pass even if the ball keeps bouncing visually. A live fumble can be recovered and returned. Define kick-specific rules separately.
- [x] **Dive for an airborne ball.** Any player on either team, including a teammate who wasn't the intended target, can dive for a live ball if part of its remaining flight path is within reach. Check where the player's hands can meet the ball in time, including height, speed and direction. A player can be too far from the ball right now but close enough to meet it farther along its path.
- [x] **Aim the dive at the meeting point.** When a reachable opportunity exists, the normal dive input launches the player toward that point. Commit to the direction at takeoff. Keep the ball on its physical path and allow a miss. Outside reach, keep the normal directional dive.
- [x] **Catch, tip or miss.** Use actual hand contact, timing, body position and player ratings to resolve the attempt. A clean grab can become a catch or interception. A glancing touch can redirect the ball. Recalculate the reachable path after every tip so another player can dive for it before it lands. Keep collisions active when multiple players dive together.
- [x] **Check both field sizes.** Test a defender diving across a passing lane, an off-target teammate saving a short throw, a second player catching a deflection, two players colliding in midair and a pass sailing over a nearby player's reach.
- [x] **Catches.** Read the actual ball path. Slow down or work back on short throws, turn the hips and shoulders for a ball behind, attack high balls, scoop or lay out for low ones and reach away from contact. Include over-the-shoulder, sideline, one-handed, contested, tipped and falling attempts.
- [x] **Catch quality.** Keep hands, torso and feet coordinated. Check for arms passing through the body, the ball curving into a hand, instant possession outside reach and identical landings. Preserve the ability to make a difficult catch during recovery.
- [x] **Every interception.** Start an airborne slow-motion shot around the winning catch, rotate toward the new direction of play and blend into the return camera. For a low or grounded pick, use the ball's final flight and catch instead of forcing a jump. Trigger once, preserve control and avoid spoilers on failed interception attempts. Test tipped picks, both sidelines, end zones and immediate tackles.

Kicks use test impacts only. Continue visual checks of glove placement and camera occlusion on contested dives. See the [high interception sequence](screenshots/Game/HighPick.jpg).

## 5. Player selection and controls

See the [keyboard and Xbox map](control-map.md). Only the context keys and selected swaps are configurable. The carrier stays under user control during possession. A new selection follows play on defense and on contested balls.

- [x] Replace the selected-player circle with a turf-aligned ring that stays under the feet, reads over white paint and grass, and distinguishes the selected player from a pass target. Consider a small facing indicator and a short pulse on switch.
- [x] **Tab always selects the closest eligible teammate other than the current player.** Proposed reference point is the ball carrier during a run or return, the projected catch point during flight and the loose ball during a scramble. Before the snap, use the ball spot. Skip players who cannot take control. Break ties consistently. Recalculate on each press and never cycle by roster order.
- [x] Apply the same switch rule on controller. Test after an interception, during a loose-ball chase and when the nearest teammate is pinned. Preserve held movement through the switch and camera rotation.
- [x] Use the existing dive button (left click or Xbox RB) for the airborne-ball dive on either team. Aim assistance should respond to the dive press without forcing a jump or requiring a separate catch button.
- [x] Review the [current bindings](../README.md#controls) and draft separate keyboard/mouse and Xbox maps for each context below. Test them before replacing familiar inputs.

| Context | Actions to map and conflicts to test |
|---|---|
| Playbook | Folders, paging, preview, flip, favorite, confirm, back. Confirm must never snap. |
| Pre-snap | Snap, audible, motion, defensive movement, switching, coverage adjustments, blitz assignment. |
| QB | Move, target all four eligible receivers, lob/touch/bullet, handoff, scramble and throw away. Check that a pass button cannot also select the catch. |
| Receiver | Automatic attempt, aggressive, possession, run after catch, diving catch. Make each optional choice a single input. |
| Carrier | Move, juke left/right/back, spin, hurdle, dive, protect ball, flourish. Keep movement usable while triggering a move. |
| Defense | Switch to nearest, pursue, wrap, dive, swat, intercept and break a block. Preserve shared movement controls. |
| Kicking and returns | Aim, power, accuracy, kick type, return and fair catch. Test mouse sensitivity and stick dead zones. |
| Menus and camera | Pause, resume, skip a cutaway, remap, restore defaults and change input device. Keep prompts inside menus. |

## 6. Add personality after the whistle and on the run

See the [movement catalog and timing](phase-6-movement.md) for all 130 procedural routines and the in-game checks.

- [x] 30 running flourishes across ball displays, stride accents, glances, directional moves and teammate or crowd gestures. A cut or contact interrupts the move.
- [x] 25 positive and 25 disappointed reactions based on the result, contribution and recovery of each player.
- [x] 25 solo, 15 small-group and 10 team touchdown routines. Players approach from the finish, acknowledge the scorer and peel away. Missing partners reduce the group or trigger a solo.
- [x] Five skippable score camera angles with checks for blocked views and no consecutive repeats.

## 7. Complete special teams and match rules

See [match rules](../README.md#match-rules) for the implemented clock, two-point attempts, overtime and field spots. The QB doubles as kicker and the back as holder.

- [x] **Kickoffs.** Opening kick, post-score kick, coverage lanes, return blocking, touchbacks, sideline outcomes and live returns.
- [x] **Punts.** Fourth-down decision, aim, hang time, rush and blocks, fair catches, muffs, bounce, roll, downing the ball and possession changes.
- [x] **Field goals.** Spot and distance, snap, hold, approach, kick, rush, blocked attempts, posts, makes, misses and the resulting score and field position.
- [x] **Full-game decisions.** Choose game length, win condition, clock rules, timeouts, halftime, extra points or two-point tries, ties and overtime. Define which kick results replace today's automatic starts at the 20. Add a final score, player stats and rematch flow once the rules are settled.

## Suggested order for the first playable pass

1. Reproduce the recovery loop, fix get-ups and broken tackles, then check sideline momentum and upper-body running.
2. Test the selection ring, nearest-player switch, pre-snap defense and CPU scramble decision on both fields.
3. Play one complete series with a huddle, offensive and defensive calls, one blitz, separate snap and post-play reactions.
4. Test catches, ball rebounds and the interception camera against live pursuit.
5. Expand the playbook and finish control mapping. Add the kicking game and complete match rules.
6. Review a small sample of each animation family in live gameplay before producing the full library.
