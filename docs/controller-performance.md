# Practice controller performance

Restart Rushyard to load the new Linux executable and SOMA worker. Both field sizes use the same contact code.

## 7v7 and 8v8 pileups

The recovery test starts every actor at once, integrates their landings and measures updates until they stand up. These numbers cover only the worker. They exclude Unreal rendering and the current live tackle pair. A separate copy of the game was running on the same GPU during testing.

| Independent recoveries | Previous median | Updated median | Previous 95th percentile | Updated 95th percentile |
|---|---:|---:|---:|---:|
| 5 | 6.85 ms | 3.18 ms | 13.26 ms | 6.74 ms |
| 9 | 10.84 ms | 4.10 ms | 19.13 ms | 7.74 ms |
| 14 | 17.52 ms | 5.50 ms | 26.93 ms | 9.45 ms |
| 16 | 18.97 ms | 5.86 ms | 28.24 ms | 9.53 ms |

At 14 actors the measured median speedup was 3.19× over a full fall and rise. The first 24 ticks alone went from 12.69 to 7.83 ms. The 4× target remains open. Each active athlete still gets a fresh solved pose at 60 Hz.

The optimized worker uses one articulated body per detached player. It batches controller observations, uploads them in one transfer and runs independent MuJoCo solves in parallel. Get-ups reuse the joint curve for the same support side and time. Starting orientation, support forces and contacts still come from each player's simulation. The scalar comparison checks mixed launches, impacts, get-ups and slot reuse over 165 ticks with fixed motor targets.

## Rendered 7v7 replay

The same updated Linux executable ran 14 scripted scenarios with each worker at 1280×720 offscreen, uncapped. Both runs completed the gameplay checks and produced 2,933 post-warmup frames, including 914 frames of paired contact and 103 five-body recovery requests. Each column is one run. An existing game session remained open on the same GPU.

| Measurement | Previous worker | Updated worker |
|---|---:|---:|
| Mean time for a five-body recovery packet | 15.45 ms | 6.59 ms |
| Mean time for a paired contact packet | 8.64 ms | 6.92 ms |
| Game thread, 95th percentile | 22.50 ms | 15.57 ms |
| Active tackle frame, 95th percentile | 29.29 ms | 27.39 ms |
| Active tackle frame, 99th percentile | 37.14 ms | 40.02 ms |
| Mean GPU frame time | 18.91 ms | 20.67 ms |
| Mean FPS during active tackles | 47.19 | 47.10 |
| Mean FPS across the full replay | 50.34 | 47.25 |

The physics worker took less time. The replay showed no average FPS gain. GPU load varied during the tests. The original pre-change build measured 53.73 FPS with a 31.96 ms 95th percentile for active tackles. It used the older gameplay rules, so the table isolates the worker change by keeping the executable fixed.

## Earlier 5v5 measurements

These measurements come from the packaged 5v5 practice drill on the Ryzen 5 3600 and RTX 3080. Each run played the same 14 scripted scenarios at 1280×720, offscreen, uncapped. Frame time is wall time between practice ticks after excluding 96 warmup samples. The game launcher still caps practice at 60 FPS. The 95th percentile is the time that 95% of sampled frames met or beat.

| Measurement | Original | Optimized repeat | Final build |
|---|---:|---:|---:|
| Mean across 2,933 frames | 8.29 ms | 6.21 ms | 6.24 ms |
| 95th percentile across all frames | 20.04 ms | 10.51 ms | 10.57 ms |
| Frames over 16.67 ms | 266 | 34 | 32 |
| Mean during active pair simulation | 13.07 ms | 8.23 ms | 8.33 ms |
| 95th percentile during active pair simulation | 26.75 ms | 12.23 ms | 12.44 ms |
| 99th percentile during active pair simulation | 32.75 ms | 19.35 ms | 24.59 ms |
| Active pair frames over 16.67 ms, out of 885 | 235 | 16 | 19 |
| Unreal game thread 95th percentile, separate CSV | 19.91 ms | 10.31 ms | 10.49 ms |

The repeat preceded the final reuse of entry coordinates and the pressure scan optimization. Results vary between runs. Gameplay still has occasional long frames. A special-move sequence missed the handoff on take 8 in an earlier run, including a run with CUDA graph replay turned off. Both final ten-outcome runs passed. Check the full sequence when investigating, since the preceding play ended differently in the successful runs.

## What runs when

- The main pair and three-body interactions still wait for current inputs. Independent recoveries share an ordered packet. After the last launch velocity input at tick nine, Unreal sends the next independent update as soon as the animated reference poses are ready. The worker can solve during rendering. Unreal checks actor and age before applying a response and discards results for retired bodies.
- The worker reserves 16 recovery slots for throwing practice. Only active slots are stepped. It converts their poses together, runs one neural evaluation for the bodies due in each group, then steps separate MuJoCo worlds on up to four CPU threads. Passive falls skip inference until rise. Active pairs and airborne players stay at 480 Hz. With three or more independent bodies, each moves to 240 Hz after six grounded ticks. The normal policy cadence stays at 30 Hz.
- The GPU path keeps buffers allocated and captures the FP32 network for 1, 2, 3, 14 and 16 rows. Intermediate batches use the next larger capture. The separate cached model replaces the two CPU-only Atan operators with a range-reduced polynomial. Original weights and model file are preserved. On startup each capture is checked against the original. The regular ONNX session handles unsupported or failed captures. The CPU path remains available.
- A C++ helper reads MuJoCo contacts in their original order. The worker uses the NumPy path when the helper is absent or the scratch space fills. Python still coordinates the worker.

## Limits and checks

The earlier worker-only launch stress test ran 24 ticks per group, including 13 batched evaluations. Seven simultaneous recoveries took 6.8 ms median and 9.6 ms at the 95th percentile. Fourteen took 13.5 ms median and 18.7 ms at the 95th percentile. These exclude Unreal rendering, other gameplay and live pair simulation. A full 7v7 game at a locked frame rate remains unverified.

The native scan matched 480 comparison steps with 19,964 cross-body patches. Over 300 one- and two-body controller evaluations the largest observed target change was 0.000158 radians. The replay is numerically close but cannot guarantee identical trajectories. FP16 input transport changed a motor target by up to 0.026 radians. A 240 Hz passive fall test shifted a foot by up to 0.206 m. Both reduced-quality options remain disabled.

## Reproduce

Run these from the project root. The cache build is only needed after changing the checkpoint, acceleration code, or environment. It requires the local training environment for ONNX export and the field environment for MuJoCo. RUSH_EXPORT_PYTHON can point at another interpreter with those dependencies.

```bash
bash tools/field/prepare-performance.sh
python3 tools/field/profile_game.py --skills
source tools/field/env.sh
"$py" tools/field/test_worker_performance.py --pileup
"$py" tools/field/test_recovery_equivalence.py
```

Runs are saved under `~/.cache/rushyard-athlete/frame-times/`. Use `python3 tools/field/profile_game.py --report <run-folder> [<run-folder> ...]` to compare saved samples and Unreal CSV counters.

For isolated comparisons, set `RUSH_GRAPHS=0` to use the original ONNX network, `RUSH_NATIVE=0` to use the NumPy scan and Python recovery loop, `RUSH_RECOVERY_THREADS=1` to serialize independent simulation, or `RUSH_CONTACT=cpu` to use the CPU provider. Set `RUSH_WORKER_TIMING=1` for per-request timings in the worker log printed by the launcher. Each line lists the operation, request count, and milliseconds. Operation 3 is a probe, 4 a live pair update, 5 a possession landing and 7 a recovery batch.
