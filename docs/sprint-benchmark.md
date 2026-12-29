# Measuring the Rushyard sprint

[Inspect the two projections](sprint-benchmark.html) · [Read the results](../art/MotionLab/Benchmark/result.json) · [Check every frame](../art/MotionLab/Benchmark/step_errors.csv)

The question here is specific. Once the athlete reaches a steady sprint, how closely do Unreal's joint positions match the side-view sprint measurements at the same point in a stride?

## Scoring

Each simulation step passes if **all 16 positions** fall within 20% of a torso length of the reserved reference median. To hit the 95% target at least 91 of 95 simulated steps must pass. The separate landmark score, PCK20, counts the fraction of individual positions inside that same tolerance. PCK10 halves the tolerance. A high landmark score can coexist with a low full-step score.

- The capture comes from the first Motion Lab drill. Unreal logs the athlete's world coordinates at 60 Hz. The comparison uses the field length and vertical axes, an orthographic side view. Motion Lab accelerates the runner from a standing start over the first 35 steps. The comparison uses steps 48 through 142 of every capture.
- Both sides contribute a shoulder, elbow, wrist, hip, knee, ankle, heel and toe. The foot points in Unreal are cleat probes. The footage estimates the heel and a midpoint across two toe points. During a raised foot recovery the shoe tip can extend past the estimated toes.
- Each frame uses its hip midpoint as origin. The median distance from the shoulder midpoint to the hip midpoint across a clip supplies one length scale for that clip. No best-fitting camera rotation, per-joint offset, frame search or motion smoothing is applied by the evaluator.
- A reference leg's forward ankle crosses behind the hip in stance. That event defines 7.5% of a cycle under the same convention used in the original calibration. Complete cycles must pass cadence, landmark confidence, excursion and continuity filters in `calibrate.collect`. The reference consists of coordinate medians across both legs within ±2.8% of the requested phase. The right leg uses a half-cycle offset from Unreal's left leg phase.
- The scorer requires confidence of at least 0.40, both hips present, and at least 10 observations for each median. The two pose detectors' ankle positions are paired one-to-one. Foot readings more than 30% of a torso length from the corresponding ankle in the other model are excluded. A missing engine point or incomplete capture stops the evaluation.
- A second check interpolates the captured engine poses at the phase of each usable observation and compares those positions with the individual footage measurements. A full reference frame needs both legs and all 16 visible landmarks. The source CSV leaves missing distances blank.

## What the result can establish

The check uses one [sprint compilation](https://www.youtube.com/watch?v=OTnZ1UhZeZI). The [36 earlier windows](../art/MotionLab/Benchmark/training.csv) supplied the current stride fit. Thirty-five contributed 452 accepted leg cycles. The [10 later windows](../art/MotionLab/Benchmark/holdout.csv) from frame 43,179 onward supplied the comparison. Of 1,612 reserved frames, 1,184 contributed measurements from 135 accepted leg cycles. They contained 13,891 usable points. Only 364 frames had both limb cycles and all 16 visible points.

This is a retrospective split. An earlier sprint implementation had access to all 46 windows. The reserved capture results are useful for comparing revisions, with further testing needed on new footage before claiming generalization. The underlying measurements are model estimates, and a confidence score is not a position accuracy score. The comparison isolates stride shape after phase alignment. It does not measure online timing errors, changes of direction, depth, player contact, or other moves in the animation registry.

The initial capture stores the first 36-window fit and its Unreal measurements in [Baseline](../art/MotionLab/Benchmark/Baseline/result.json). Its saved header records the prior fit, so it stays fixed when the active solver changes. Development comparisons use only the earlier shots and are kept separate from the reserved results.

## Reproduce

Use a Python environment with NumPy. Run from the repository root. The scorer reads the project's measurement archive and verifies that the active stride header matches a fresh fit using the 36 earlier shots. Regenerating the header is optional if it is already current.

```bash
tracks=$(mktemp -d)
unzip -q art/MotionLab/Tracking.zip -d "$tracks"
python3 tools/motion/calibrate.py "$tracks/raw" "$tracks/feet" --holdout-from 43179
```

To recompute from the stored simulation, use the following commands.

```bash
python3 tools/motion/benchmark.py art/MotionLab/Benchmark/UnrealSprint.csv
python3 tools/motion/benchmark_view.py
python3 -m unittest discover -s tools/motion -p 'test_benchmark.py'
node tools/motion/test-benchmark-view.cjs
```

To measure a new build, use the following commands. The final command returns a failure status until the complete-step target is achieved. A native engine capture is required after changing the solver. Matching the source header alone cannot establish which binary emitted a log.

```bash
./"Play Unreal.sh" -YardAudit -unattended -nosound -RenderOffscreen -stdout -FullStdOutLogOutput > "$tracks/engine.log" 2>&1
python3 tools/motion/benchmark.py "$tracks/engine.log" --development
python3 tools/motion/benchmark.py "$tracks/engine.log"
python3 tools/motion/benchmark_view.py
python3 tools/motion/benchmark.py "$tracks/engine.log" --require-target
```

The viewer uses the project's bundled fonts. The layout test uses Playwright Core and Chrome. Set the CHROME environment variable to another Chromium executable if necessary.
