# Steering 01 · Local experiment

The retained compact controller came from round 7 of run 20261226-153655-fast-4c82. It inherited the best weights from 20261226-153354-fast-9b41. The archived ONNX graph includes the NVIDIA decoder. It consumes current body state and a direction and speed command. The Unreal play still uses its previous controller.

| Controller | Passed on 28 scenarios | Stayed up | Median GPU policy time for 14 |
|---|---:|---:|---:|
| [GPC with LoRA](gpc-initial.json) | 20 | 22 | 24.82 ms |
| [Initial compact](compact-initial.json) | 20 | 24 | 1.10 ms |
| [Refined compact](challenge.json) | 27 | 28 | 1.01 ms |

All three used seed 7081. These are separate runs on the RTX 3080, with a batch of 14 independent athletes. Timing covers generating joint targets from prepared observations and copying the result back to the CPU. It excludes physics, rendering and preparation of the observations. The initial GPC session took 45.42 seconds, the initial compact session took 18.40 seconds, and the refinement session recorded 71.72 seconds including initialization and restarts.

## Fresh trials and limits

After selecting the refined weights, the [three additional seeds](holdout/results.json) passed 84 of 84 trials. Each seed used 14 turns without a shove and 14 with a shove. Each trial lasted 138 decisions, or 4.6 simulated seconds. Requested speeds were 2.20–3.05 m/s. Turns ranged from 0.28 to 0.86 radians, and the lateral force ranged from 100 to 270 N over three decision steps. Every trial used the same physical body and starting state. The pass rule required all three conditions.

- The pelvis stayed above 0.60 m at the sampled instants.
- Displacement after the turn exceeded 0.40 m toward the requested side.
- The final one-second average velocity was within 1 m/s of the requested velocity vector.

These trials measure short jogs, steering and balance. They do not establish football realism, sprint performance, tackle handling or multiplayer frame rate.

## CPU export

The [ONNX test](onnx.json) compared joint targets against the PyTorch model over 100 decisions for batch sizes 1 and 14. Maximum absolute discrepancy was 0.00072 radians. A [separate CPU-only smoke test](cpu.txt) recorded 7.03 ms median per 14-athlete decision including physics. It used independent worlds and no renderer. None of these are Unreal FPS measurements.

The included NVIDIA model card and license describe the upstream foundation. This project's separate learned controller uses the frozen decoder. Retain those notices and review any data and distribution rights before public release.
