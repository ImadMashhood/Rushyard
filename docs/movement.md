# Rushyard movement report

In Unreal, launch `Play Motion Lab.sh` and press Tab to change drill sets. Use 1–6 for the drill, arrows to step, Space to pause, V for camera, B for the bones and S for rate. Esc exits. [Review the first six drills](footwork.html) or [review drills 7–18](field-tests.html). The videos show every other 60 Hz step. The in-game lab can also show the intervening poses.

## Coverage across eight phases

| Phase | Implemented in this build | Limits |
|---|---|---|
| Movement | Walk, sprint, stop, direction-relative foot sweep, plant loading, turn, backward and lateral steps. The ankle solve uses both sole points and a temporary toe anchor. | Hard cuts can still slide. Only sprint has a full projected pose benchmark. |
| Contact | A live grip shares incoming velocity. Runner effort, entry angle, a second grip and balance can change the outcome. | [Planar contact model](contact-motion.md) with reach-limited hand placement. Bodies can overlap. |
| Quarterback | Set, roll, retreat, arm slot, pressure, early release while wrapped and follow-through. | Throw timing uses a measured load interval. Footwork shares a procedural solver. |
| Receiving | Route anticipation, high and low targets, contested reaches, directional catches, drops and a two-hand tuck. | [Grip and wrist checks](air-motion.md) cover one pass in two views. Hand targets can exceed reach. |
| Blocking and defense | Pad engagement, resistance, shed, pursuit angle, backpedal and an extra tackler. | Hands use approximate target positions. No full-body physical collision engine. |
| Carrier and arcade | Spin, hurdle, stiff-arm, overdrive posture, ball security during a wrap, vault landing compression. | The hurdle uses a timing window. The stiff-arm resolves by range and timing. |
| Post-play | Brace, rise, protect an injured area, guard, follow-up hit, recovery timing feedback, whistle and score gestures. | Injury region is cosmetic. There is still one scripted scan sequence. |
| Verification | Per-step foot heights, state logs, ball attachment, two independent playback controls, training and held-out sprint measurements. | These checks do not provide a universal score for the animation library. |

The [registry](motion-registry.html) describes each of the 582 requested motions and 24 example sequences. A calibrated status means at least one part of the response uses a measurement. Authored includes partial solutions. Scripted entries belong to the fourth-down sequence. None of these labels imply a complete or individually verified performance.

## Sprint results

The [comparison viewer](sprint-benchmark.html) overlays the two projected skeletons. A step passes when every one of 16 landmarks is within 20% of torso length of the reference median for that stride phase. This is roughly 10 cm on the game athlete. The target requires 91 of the 95 steps to pass. [Scoring and replication](sprint-benchmark.md) describes the phase alignment, visibility filters and camera limitations.

| Test | Complete steps or frames passing | Individual points passing |
|---|---:|---:|
| Earlier build vs reserved median | 0 / 95 | 74.0% |
| Revised build vs training median | 93 / 95 | 99.9% |
| Revised build vs reserved median | 54 / 95 | 96.9% |
| Revised build vs individual reserved frames | 0 / 364 | 51.0% |

The complete-frame goal remains open. The 364 individual frames are those with both leg cycles and every landmark available. No single performer supplied the game animation. This is a retrospective split because the earliest prototype used the entire sprint collection. The revised curve used only 452 cycles in 35 usable shots from the 36 training windows. The ten reserved windows cover 135 cycles. Additional validation on new camera angles and independent players is still needed.

## Reference and engineering checks

- [Tracking archive](../art/MotionLab/Tracking.zip) contains the first 9,208 measured frames over 69 windows. [Reference index](../art/MotionLab/references.csv) uses inclusive ranges. See the annotated [sprint](screenshots/Pro/FootStudy-Sprint.png), [cut](screenshots/Pro/FootStudy-Cut.png) and [pass](screenshots/Pro/FootStudy-Throw.png).
- [Shuttle archive](../art/MotionLab/ShuttleTracks.zip) adds 800 tracked frames over seven windows from the same running back source. The analysis excluded 11 frames after an identity switch. The [summary](../art/MotionLab/ShuttleSummary.json) informed an approximately 234 ms plant and 13.7 cm hip drop at full load. Those are targets, not validation of the resulting cuts.
- [Unreal featured-player measurements](../art/MotionLab/UnrealFeet.csv) and [additional field measurements](../art/MotionLab/FieldFeet.csv) use one point on the heel and one at the front of each shoe. [Drill audit](../art/MotionLab/DrillAudit.json) covers 143 ticks per drill, from 0 through 142. It checks whether the events occurred and whether either point crossed the flat ground plane.
- The [Blender scene](../art/MotionLab/SprintReview.blend) is an independent in-place 4.4 m sprint. Its [audit](../art/MotionLab/SprintAudit.json) measures the actual sole vertices. The chart uses the lower of the two toe regions. Its clock is independent of the Unreal video.
- [Wrist comparison](../art/MotionLab/AirHoldout.json) covers two held-out releases and two held-out receptions. A single pass does not represent all four reference movements. Height errors use a 50-unit torso. [Grip checks](../art/MotionLab/AirAudit.json) measure proximity to the game ball.
- Both foot detectors and the body tracker use estimated 2D landmarks. The diagnostic overlays weight the two toe estimates by confidence. The sprint fit averages them only when both toes and heel meet the 0.40 confidence threshold. The ankle remains the hinge.

## Priorities for realism

1. **Sprint knee motion.** Knees were the furthest point from the reference in 33 of the 41 failed steps in the [sprint comparison](../art/MotionLab/Benchmark/step_errors.csv). Record a second angle of the same sprint and measure hip rotation and knee lift together. Reserve a new set of athletes before fitting another curve.
2. **Pass protection.** Inspect drill 12 at step 136. Across 699 paired observations, [torso and helmet overlap](../art/MotionLab/PadAudit.json) averaged 9.51 cm before correction and 0.18 cm afterwards. Eight observations still exceeded 5 cm and this hit reached 26.02 cm. Detect approaching contact one step earlier and check the new run for foot sliding.
3. **Assisted tackles.** Record both defenders and the carrier from synchronized views. Measure first glove contact, loss of balance, knee impact, roll and separation. Include defender-to-defender contact and glove clearance in the checks.
4. **Foot plants.** Measure horizontal heel drift during loading and toe drift at push-off. Zero ground penetration can coexist with sliding. Include hard stops, angled cuts, lateral shuffles and vault landings.
5. **Receiving.** The four reserved events show larger wrist errors for catches than releases. Split catches by ball height and angle before fitting another reach. Score both wrists, ball position and the interval from touch to secure possession.
6. **Post-play.** Prioritize distinct falls and recoveries by impact direction. Check that the player bears weight on a planted hand or foot before rising. Tie the protective posture to the side of contact.

## Rebuild the checks

Use Python with NumPy, the project Node dependencies and Chrome. Set `PLAYER_PYTHON` to Python with Blender bpy and NumPy. Run these commands from the repository root. The full capture renders 1,296 images, then encodes the two silent videos and rebuilds their viewers.

```bash
tracks=$(mktemp -d)
unzip -q art/MotionLab/Tracking.zip -d "$tracks"
python3 tools/motion/calibrate.py "$tracks/raw" "$tracks/feet" --holdout-from 43179
python3 tools/motion/air_calibrate.py
"$PLAYER_PYTHON" tools/motion/blender_review.py --seconds .425217776
bash tools/motion/audit.sh > "$tracks/editor.log" 2>&1
bash tools/motion/capture-all.sh "$tracks/film.log"
python3 tools/motion/verify_all.py "$tracks/film.log" --compare "$tracks/editor.log"
python3 tools/motion/pads_check.py "$tracks/film.log" --compare "$tracks/editor.log"
python3 tools/motion/benchmark.py "$tracks/film.log"
python3 tools/motion/benchmark_view.py
python3 tools/motion/registry.py --check
node tools/motion/test-review.cjs
node tools/motion/test-field-tests.cjs
node tools/motion/test-benchmark-view.cjs
```

## Other smoke tests

`bash tools/motion-preview.sh` uses a packaged Linux build and FFmpeg to create a silent 8.5-second clip. The output is `docs/screenshots/Pro/Movement.mp4`. The `-YardMotion` switch runs a practice sequence in `MotionSequence.cpp`, with selected players moved away from the camera. It uses a fixed 60 Hz match update, 30 frames per second of capture and close-up camera angles. Normal matches use the gameplay camera, live input and full teams.

Run `./"Play Rushyard.sh" -YardTest -RenderOffscreen -unattended -nosound` to review the regular camera, menu, roster, live pass, contact, and post-play actions. Run `./"Play Rushyard.sh" -YardInputs -RenderOffscreen -unattended -nosound -stdout -FullStdOutLogOutput` to exercise team choice, lineup changes, play selection and the snap.
