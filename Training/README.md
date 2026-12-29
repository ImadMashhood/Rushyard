# Breakaway Athlete Lab

[Gen 5 training, progress and resume instructions](GEN5.md)

Run `./"Train Athletes.sh"` in the NFL Rush directory. The [local dashboard](http://127.0.0.1:8786) has both the training controls and synchronized, scrubbable skeletal replays. To use another port, add `--port 8787`. The server listens only on the local computer.

[Saved steering controller](releases/steering-01/steering.onnx) · [Measurements and limitations](releases/steering-01/REPORT.md) · [Dashboard preview](../docs/screenshots/Training/athlete-lab.png)

## Start here

1. Select the compact run ending in **4c82**. Switch the trial to **Left + shove** and compare the initial and retained movements. Use **Before refinement** to compare with its trained parent.
2. **Refine best** creates a separate experiment from the selected weights after all three stages pass. The child inherits the parent's two latest training batches. Its lower learning rate and harder tests target wider cuts and variations in shove timing. Parent files remain available.
3. **Start new run** starts the selected algorithm from its initial state. Both modes use the pretrained anatomical SOMA checkpoint. The round and minute limits apply to each training session. Reaching all three gates ends an initial training run early. The time limit is checked between operations, so loading and finishing a batch can extend it.
4. **Stop run** requests a clean stop. **Resume** restores the last complete round, training samples, optimizer and CUDA sampling state. It repeats an interrupted round. The budget starts fresh. Closing the web tab does not stop training. A file lock prevents overlapping workers.
5. **Validate** reloads the retained weights and runs 28 additional scenarios. Compact controllers also export to ONNX and undergo CPU checks. The full GPC adapter requires the NVIDIA foundation and PyTorch. Validation and export run separately from training budgets.

Training is local. No chat model, hosted inference, API key or internet connection is used for an installed training session. The CUDA setup and the ONNX gameplay candidate have different requirements. Initial installation needs downloads. To rebuild the training environment use `bash Training/setup.sh` on Linux with a CUDA-capable NVIDIA driver, Git, curl and uv. The existing machine has a dedicated Python 3.12 environment at `~/.cache/rushyard-athlete/training/venv`. The setup check passed here. Reinstallation on a blank machine is untested.

## Command line

From the project root, while the GPU worker is idle, choose the matching action.

```bash
./"Train Athletes.sh" train --mode fast --minutes 10 --rounds 8
./"Train Athletes.sh" train --mode gpc --minutes 10 --rounds 8
./"Train Athletes.sh" train --parent 20261226-153655-fast-4c82 --minutes 15 --rounds 20
./"Train Athletes.sh" train --resume 20261226-153655-fast-4c82 --minutes 5 --rounds 5
./"Train Athletes.sh" export 20261226-153655-fast-4c82 --seed 7081
./"Train Athletes.sh" cpu
```

The CPU command runs the archived controller in 14 independent MuJoCo worlds. It can also be run directly with `python Training/cpu.py` using NumPy, MuJoCo 4.2 and ONNX Runtime CPU. It uses an initial standing state, the XML and settings under art/Field/Controller, and the export. No motion library, PyTorch, NVIDIA runtime or external model files are needed for this CPU path.

## Learning and evaluation

The pinned [NVIDIA ProtoMotions](https://github.com/NVlabs/ProtoMotions/tree/ad3be4df7d0841c30d2cb1e26d2a60262ce43b6d) anatomical GPC checkpoint contains a motion prior, a tracker encoder and a joint decoder. The trainer verifies the 856,000,867-byte checkpoint against NVIDIA's SHA-256. Physical states come from CPU MuJoCo worlds at 480 Hz. Policy decisions and labels run on CUDA at 30 decisions per simulated second.

- **Compact** learns a 40-value continuous input to the fixed NVIDIA FSQ decoder. It imitates the tracker codes and joint targets. This model bypasses the autoregressive transformer at inference.
- **GPC** trains conditioned rank-eight LoRA parameters on the frozen transformer to predict eight discrete teacher tokens. Evaluation uses greedy autoregressive decoding.
- **Teacher** uses the existing short starter jog, a stationary target and transformed directions to label simulated states. Later batches mix in actions from the current policy. This is supervised imitation with data collected during simulation. No reinforcement learning or new football footage is involved.
- **Inputs at runtime** are current body positions, XYZW rotations, linear velocities, angular velocities and the requested world heading in radians and speed in m/s. The 52 outputs are joint targets in the order used by the Breakaway rig. There is no clip selector, reference timeline or future-pose input.
- **Stages** train launch and hold, directional cuts, then lateral shoves. The trainer evaluates every stage each round. The eight fixed drills score terminal velocity error with a zero for a pelvis below 0.60 m. For an upright trial the score is 100 times exp(−error / 1.45). The gate also tests standing drift, turn direction and previous skills. Thresholds are in [curriculum.json](curriculum.json).
- **Selection** keeps the strongest eligible candidate in a separate checkpoint. Unsuccessful updates can keep learning until an earlier stage fails or a plateau triggers rollback. A plateau also reduces the learning rate. During refinement the eight additional stress trials determine selection, so the highest ordinary drill score may differ from the retained round.

## Files and repeatability

Each session writes to `Training/runs/<run id>/`. Start with status.json, REPORT.md and history.jsonl. The replay pair is baseline.json and best.json. The selected adapter is best.pt. The recovery files are champion.pt and resume.pt. Samples from the most recent five rounds are retained. Run folders stay local and are excluded from Git. Launching the trainer again after an interrupted run requires an explicit resume. For tests, run `~/.cache/rushyard-athlete/training/venv/bin/python Training/test_lab.py`.

The [archived first release](releases/steering-01/) preserves the trained actor and results separately from mutable sessions. Do not use it as a replacement for the game's current motion tracker. Their inputs differ, and this controller has no football-specific arm commands. The production game and the existing Breakaway preview remain unchanged.

The simulation uses one body, flat terrain and an identical starting posture. Future work should test unobserved starts, longer episodes, moving stops, ground contact and foot slide against real athletic references before advancing to sprints. No visual-fidelity threshold has been demonstrated.
