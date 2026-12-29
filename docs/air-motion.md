# Throw and reception review

The live passing solver uses the moving player, release lane and nearby defenders. The fourth-down showcase keeps its authored pose timing and ball path. In the motion lab use **3** for a throw and **4** for the matching catch. Pause with Space and use the left and right arrows to inspect individual simulation steps.

## What to look for

- In the pocket, the quarterback scans with the helmet and shoulders and keeps both hands on the ball. The throwing hand rises above the shoulder, accelerates into extension and sweeps across the body. Run direction, depth and pressure change this path. A live wrap can shorten the release if the passer escapes in time.
- The receiver follows the upcoming route tangent, then directs the helmet and chest toward the incoming pass. The final quarter second brings both palms up. A wide pass leads with the nearer hand. The last target stays relative to the receiver through the turn into the tuck.
- The nearest covering defender can reach toward the two solved receiver palms. A distant miss reduces the visual pull of the pass toward the gloves. The game still decides possession, interception or incompletion.

Try a short pass to the back for a low scoop, a cross to the slot for a turning reception, and a long outside route or wall bank for an elevated reception. Roll the passer either way before a throw and watch the shoulder position change. In close coverage inspect the defensive hand at the catch point.

## Measurement basis

[Annotated events](../art/MotionLab/events.csv) index the local [tracking archive](../art/MotionLab/Tracking.zip). Four throw annotations produced a median 0.167 s interval between the tagged foot plant and release. The initial pose in the game approximates that plant. A short or pressured pass can compress the interval. All four release annotations are approximate.

Six receptions produced three projected wrist-height bands relative to the shoulder midpoint, around −17.1 cm, −2.0 cm and +34.8 cm. The observed median downward pull over the following five to nine source frames was 20.4 cm. These estimates use the vertical span between shoulders and hips scaled to 50 cm, with a minimum confidence of 0.4 for each input. Camera elevation, torso lean, perspective and occlusion all affect the projection. The [calibration record](../art/MotionLab/air-calibration.json) identifies the contributing windows. Four other windows remain excluded for validation.

These measurements constrain timing and target choice. The hand trajectories, rotations, contest response, lane selection and finger curl are authored. A calibrated timing value or wrist band does not establish a percentage of matching frames. The game uses an idealized ball trajectory, and occluded grips, sideline toe taps, diving receptions and independent defender possession are outside this pass.

## Rebuild and test

From the project root run the following.

```bash
python3 tools/motion/air_calibrate.py
g++ -std=c++20 -O2 -Wall tools/motion/air-test.cpp -o /tmp/rushyard-air-test
/tmp/rushyard-air-test
```

The CPU test crosses both directions, four route calls, four receivers, direct and bank passes, and four release times. It checks 256 scenarios and 15,670 timing samples, including right and left lanes, wrap pressure, contested arrivals, long misses, powered catches and preservation of the showcase timing. It exercises mathematical controls, without checking the rendered mesh.

## Engine checks

```bash
bash tools/motion/audit.sh > /tmp/rushyard-audit.log 2>&1
python3 tools/motion/air_check.py /tmp/rushyard-audit.log
python3 tools/motion/air_holdout.py /tmp/rushyard-audit.log
```

[Engine readings](../art/MotionLab/UnrealAir.csv) record the visible ball, two palm targets, shoulders and wrists at 60 Hz. [The grip audit](../art/MotionLab/AirAudit.json) checks one standard pass from two camera drills. It measures center-to-palm distance during the set, throw, first step in flight and first step of possession. The tolerances are engineering checks of the ball attachment. They do not measure agreement with footage.

[The wrist comparison](../art/MotionLab/AirHoldout.csv) aligns the last held step to two excluded release events and the first possession step to two excluded catches. It compares wrist heights at eleven source frames per event with no speed or phase search. Individual fingers and ball tracking are outside the test. Values are normalized to a torso length of 50 units, using a 49.8 cm rest length for the game. The [error summary](../art/MotionLab/AirHoldout.json) includes missing wrists in the coverage denominator. Different pass heights, camera angles and uncertain event annotations limit the comparison. A full-body accuracy target would require aligned, independently annotated actions.
