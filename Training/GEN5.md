# Gen 5.5 • Controller practice

[Live progress](http://127.0.0.1:8787/) · [Earlier Gen 5 run](http://127.0.0.1:8787/sprint) · [Skeletons](http://127.0.0.1:8787/skeletons)

Run `./Play\ Controller.sh` from the project directory with the Unreal 5.9 editor module built and the athlete training environment installed. Use the left stick to move, RT to sprint, Y to reset, Menu to pause and X to change cameras. The keyboard equivalents are WASD, Shift, R, Space and V. Hold Ctrl with WASD to walk. B toggles bones and T toggles slow motion. Controls are field-relative with up toward the far end zone. A reset picks up the latest saved controller. A fall or field exit ends the attempt. A new attempt waits for a movement command. Release the stick during a run to ask the runner to stop.

This is a solo development test. It runs the physics and motion network on the CPU through a local process, separate from the existing seven-player sides. Unreal sends input at 30 decisions per simulated second and renders interpolated poses. Each decision runs 16 physics substeps on the existing cleat preset. The launcher's Python environment still needs the training dependencies and pretrained files. An automated input check can run with `./Play\ Controller.sh -SoloCheck -nullrhi -unattended -nosound -stdout`. Look for SoloCheck PASS. This checks input delivery, movement and release requests. Braking quality has its own training test.

Gen 5 paused at round 427. Gen 5.5 copied the retained round 331 runner to `runs/gen5-5/foundation.pt`. Both fast and slow adapters and the decoder remain frozen. The new layer learns corrections from physical movement. Fourteen numbers adjust pace and steering. Three groups of 40 can change the decoder input when braking, restarting or turning. No root motion or joint positions are scripted. The default radial deadzone is 10%. Half stick requests 3.5 m/s and full stick requests 5 m/s. Full stick plus full trigger requests 5.33 m/s. The earlier 10.50 m/s goal remains separate.

Each search round uses 16 candidates in 256 GPU worlds, varied commands and grip, and samples of earlier drills. The leading candidate gets a ten-second CPU physics test at standard grip with GPU network inference. These fixed checks guide selection, so they are not independent evidence of generalization to real players. One replay per check records the weakest lane in the active drill. The dashboard updates every four seconds. A phase entry checks the existing runner and can share a round number with the previous phase. History and replays use both phase and round as identifiers.

All eight pelvis heights must remain above 0.60 m for every check. The score uses half-second planar velocity against the stick vector, with a reduced penalty for the initial acceleration and large transitions, and a separate term for the ending. Each fallen lane scores zero. Active and earlier controller drills require 80. Two fixed pace sweeps require 77 each. A neutral input of at least 2.5 seconds also requires at most 0.75 m/s over the final half second for every runner. These controller scores differ from the legacy sprint scores. The six drills progress automatically on passing. The controller run stops after cuts and reversals and does not replace the original game controller or resume the separate sprint curriculum.

To stop at a completed round, run `touch Training/runs/gen5-5/STOP` from the project root. Wait for Paused, then resume with `./Train\ Athletes.sh control --resume`. Only one trainer can hold the worker lock. The saved weights, phase, round and history live in `Training/runs/gen5-5/progress.json`. Do not delete the foundation or the progress file when resuming.

# Gen 5 • Athletic running

## Paused adaptive run

[Dashboard](http://127.0.0.1:8787/sprint) · [Skeleton drawings](http://127.0.0.1:8787/skeletons) · [Offline viewer](references/skills/Skeletons.html)

The current run starts from the exact fast, slow and critic weights of archived round 871. Its history, optimizer, candidate comparisons and pass records started fresh at 3.50 m/s. The previous run, replays and continuation checkpoint are preserved in runs/gen5-02-archive-r871. The original model for the fresh tests is runs/gen5-02/initial.pt. The round number describes the current run only.

All Gen 5 speed and drill passes now require 80 points, all eight athletes upright for the entire five-second test, drift below 1.25 m and velocity error below 0.60 m/s. The 6.00 through 10.50 m/s adaptive speed stages require error below 0.30 m/s. At each full stage, both grip checks require 78 and previously mastered speeds require 77. Previously passed non-speed drills still need 80. The final Shove pass requires 80 on every Gen 5 stage at normal, low and high grip. The trainer checks saved weights first on resume and at each new target. A saved-model pass gets a replay and a history row with zero updates and zero training samples. A failed check consumes no round. The first failing check is logged for each new training attempt. The later football skill threshold remains 66.

The dashboard offers a variable-length training replay and a fixed five-second standing test. Training shows two fixed lanes from the batch before the model update, one standing and one flying. A fall is the first sampled pelvis height at or below 0.60 m. The grade is based on all eight standing trials after the update. The normal-grip ten-second endurance check is mandatory for Gen 5. Select the 10 s result in a new round to see the earliest fall and longest survivor.

To stop at a checkpoint and later resume, run these commands separately in the project root.

```bash
touch Training/runs/gen5-02/STOP
./"Train Athletes.sh" sprint --run gen5-02 --resume --rounds-per-stage 100
```

The local dashboard runs independently via Training/serve_sprint.py. It checks results every five seconds and reloads updated interface code automatically. A paused replay stays on the same frame.

- Two candidates take alternate rounds, so the GPU holds one simulation batch. After two attempts without a new retained model, that candidate halves its learning rate. After four it discards the branch and restores the best model on its next turn. Each reset scales the starting learning rate by 0.8, down to 40% of its original value. Balance and accuracy specialists are recorded separately. Each full stage is reviewed in 100-round blocks. Passing a practice target does not mark the stage complete.
- The 4.50 and 4.75 m/s steps rebuild the approach to 5.00. The normal range is 0.05 to 0.25 m/s. After 24 rounds at a gap of 0.05 m/s or less, practice can move in 0.01 m/s steps up to the missed speed. At round 841 the last pass was 5.35, so practice resumed at 5.36 and targets 5.37, 5.38, 5.39 and 5.40 after successive passes. On rounds with practice enabled, the adaptive speed checks require a worst velocity error below 0.30 m/s. The eight-runner evaluation always starts from standing. Full stage graduation also requires the two grip checks, all earlier stages and the legacy checks. The original 0.60 m/s threshold remains on legacy tests.
- The slow controller can learn during the 3.50 and 4.00 m/s stages of the fresh run. It freezes once those stages pass. Its output blends continuously into the faster policy by 4.25 m/s. The frozen weights are stored with new checkpoints and used when loading and exporting the running policy. There is no alteration to the Unreal release.
- Each adaptive batch uses 192 standing starts, 32 accelerations from a rolling start capped at 4 m/s and 32 flying starts. Moving starts preserve the whole simulated stride including all velocities. Flying starts come from a GPU rollout that accelerates from a rolling stride toward the last passed speed. Selection favors stable frames near the commanded speed, with 0.5 seconds of support history on each side. A lower launch target is used if that rollout provides no stable states. The dashboard shows the commanded ramp target. Pose reward blends the old retargeted reference with 3D limb directions from [two CMU runs](references/cmu/README.md). The separate dashboard pose metric measures local directional similarity. It is not a percentage of frame accuracy.
- The GPU rewards controlled lean, support, recovery and hip height using the simulated centre of mass and near-ground shoe estimates. Evaluations sample solved foot contact forces at the final physics substep of each 30 Hz control tick. Peak force, ground time and stride statistics are approximate. They can miss brief impacts.

## Training lengths and endurance

Each ten-round cycle includes two 3-second sessions, five 5-second sessions, two 8-second sessions and one 10-second session. Adjacent durations swap in the next cycle to balance candidates when they alternate. The speed reward uses a rolling half-second average in the field plane after acceleration, with the same penalty for overshooting and undershooting. The five-second standing evaluation, slow-speed checks and two grip tests stay in place. Before any Gen 5 practice or stage pass, the same controller must also keep all eight runners upright for ten seconds at normal grip. This includes passes made without an optimizer update. The check covers the initial pose and 300 subsequent samples at 30 Hz. The five-second score and accuracy tests still determine the numerical thresholds. Ten-second score, drift and error are recorded for diagnosis. A single fall blocks progression. At stage goals the first five seconds use the same commands as the drill, then hold the final command without repeating impulses.

The completion bonus is +4 on the last step of a completed training run. A fall earns −8 once, with no further credit in that lane. Total reward per runner is the sum of valid rewards divided by the number of athletes. The log reconstructs older adaptive totals from the recorded mean, sample count and batch size. Compare matching session lengths. The gold dashed line is the saved model’s score on the current target. Its selection also considers time upright, tracking and pose. It can differ from the highest score.

The active run applied this rule after round 224, preserving its history and saved model. The old 5.35 m/s win at round 100 had only six upright at ten seconds and was reopened. The clean earlier checkpoints remain valid.

Before resuming at round 841, the saved round 745 policy was tested on four groups of 64 simulations at normal grip. In that sample, the previous flying initialization and preserving the original fast CPU states each yielded zero five-second survivors. Both the ramped GPU start and the rolling start yielded 64. This held with and without exploration noise. This comparison measures survival only. Speed accuracy still has to pass the fixed standing test.

## Speed checkpoints

The active stage contains individual practice checkpoints. Each passed speed saves a pace file. The dashboard shows the last successful round, earlier retries and a projection based on the worker's step rules. When the 24-round fallback applies it lists the round and smaller target separately. Full stages have their own count.

The peak sprint stage follows 10.00 m/s and precedes braking. At 10.50 m/s, the top lane must cover at least 5.25 m in a rolling half-second, in addition to the final-second speed, drift, score, grip, survival and retention checks. Peak speed here describes simulated forward travel. The athlete has to earn this pass. The fastest captured reference remains approximately 5.9 m/s. Training snapshots from before the new stage can resume if still below that stage.

## Original training notes

The first session starts from [Gen 4](releases/steering-01/REPORT.md) round 7. [Open the comparison](runs/gen5-01/progress.html) to watch the highest requested speed for this stage. It reloads every 30 seconds while playing. Pause to scrub. Round zero shows the same controller twice. The right view can follow the latest attempt or the retained candidate. Each stage also saves its own comparison when passed.

## Operating the trainer

From the project root the first session uses the following command. The run name must be new for a fresh start. Install dependencies via Training/setup.sh if needed.

```bash
./"Train Athletes.sh" sprint --run gen5-01 --rounds-per-stage 100
```

To stop at the end of a round and later start another session from that checkpoint use the following commands separately.

```bash
touch Training/runs/gen5-01/STOP
./"Train Athletes.sh" sprint --run gen5-01 --resume --rounds-per-stage 100
```

The worker advances immediately when a stage passes. Each new stage starts with a fresh 100-round block. A partial block continues across restarts. At each review, improvement within the last 20 rounds earns another block. Otherwise the trainer restores the best accepted weights and optimizer, reduces the learning rate and concentrates additional trials around the weakest speed. If this focused block also ends without a recent gain, the worker pauses at a checkpoint. The pass conditions stay fixed.

The first run ended at round 150 with 109 rounds on the 5 m/s stage. Its saved files are in runs/gen5-01/archive-150. The first review counts those 109 rounds as one completed block. The next 100 start at round 151.

Optional `--minutes` and `--rounds` apply to the whole session. Checks happen between rounds. Each stage retains best.pt, and resume.pt holds current parameters, optimizer, critic, progress and CUDA sampling state. Progress and round history are in progress.json. Run folders are local and excluded from Git. This worker shares the legacy dashboard's lock and uses its own replay page. The Unreal build stays on its current controller.

## Replays and progression

See the [football motion audit](references/skills/README.md) for the Gen 6–9 footage, scoring and known limits. The live counter follows the worker while a selected history replay stays pinned. Use **Follow live** to return to current attempts. The next review round is conditional on remaining at this stage.

The [live dashboard](http://127.0.0.1:8787/sprint) follows the most recently evaluated attempt while playing. Pause to inspect a frame. Select Best saved for the retained controller or a numbered replay in history for a specific attempt. Recording began after round 368. Older attempts have statistics and only passed checkpoints have replay files.

Gen 5 advances through all 14 checks before Gen 6 starts. Each generation boundary saves a gen-N.pt checkpoint. The training order in pathway.py continues through Gen 15. Later drills are prototypes with a fixed running controller, small learned corrections and scripted commands for other players. They do not train full team strategy. On migration the trainer measures the retained controller's average upright time to distinguish zero-score attempts. The unsuccessful-attempt counter starts again for that comparison. Block counts and pass criteria stay intact.

## What changes

- Shoe contacts use six contact dimensions with experimental sliding, torsional and rolling friction coefficients of 1.20, 0.008 and 0.0002. Each training round varies them together by up to five percent. These values have no measured shoe calibration.
- GPU simulation uses 256 independent MuJoCo Warp worlds at 480 Hz and a 30 Hz controller. The [throughput sweep](warp_bench.json) replays the same 90 actions with no optimizer. The fastest physics-only batch was 512. Training uses 256 to leave room for labels, reference poses, gradients and the desktop. CPU and GPU trajectories diverge, so candidate selection runs on CPU MuJoCo with the same rig and grip.
- The compact Gen 4 actor samples 40 continuous latent values. The NVIDIA decoder drives all 52 joint targets. Training combines clipped PPO, a learned value function, supervised NVIDIA tracker labels and a penalty for drifting from Gen 4 steering commands. The reward includes velocity, upright survival, lateral drift, phase-aligned posture, near-ground shoe speed, joint target smoothness and angular speed. Shoe speed and angular speed are proxies for slip and effort.
- [Development measurements](../art/MotionLab/Benchmark/Development/result.json) supply phase-dependent arm and leg directions and cadence. They partially modify a 3D starter jog during labeling. These are projected measurements, not 3D sprint capture. No reference frames enter the deployed policy. The controller only receives observed physical state and a movement command.
- Targets progress from 3.5 through 10.50 m/s, then braking, changing pace, restarting and lateral impulses. Speed targets are goals. Validation uses eight five-second trials and repeats passing candidates at both grip extremes, along with earlier stages and the 16 Gen 4 checks. The Gen 5 speed gate requires all eight upright, the velocity limits above, under 1.25 m final lateral drift and a score of at least 80. A gate measures task performance only. Review the movement before promoting it. A shove is an external force, not a simulated opposing player.

## Skeleton review

Open [Skeletons](http://127.0.0.1:8787/skeletons) from the dashboard. The classic read-only view remains at [/skeletons/classic](http://127.0.0.1:8787/skeletons/classic). The editor uses the 475 frames in the 15 football tracks. Use Film to align the image and overlay, or 3D view to orbit and edit. Both layers have independent opacity controls. The source is monocular. Depth is an editable starting guess based on each actor's projected segment lengths, with a side-based sign convention. It cannot establish which limb is closer to the camera. Never treat this as measured 3D motion. Mark a blocked or offscreen joint hidden if its location is unknowable.

Next uncertain joint visits unresolved observations with confidence below 0.40 or two high-confidence same-joint detections within four track units. One joint on one player in one frame is saved per confirmation. Review records include a clip, source frame, actor, landmark and revision. Export JSON returns the latest corrections, with a width for conversion to original pixels. Training still reads the original tracks. No review action restarts training or updates its rewards.

The private storage folder is `~/.local/share/breakaway-review`. Keep `code`, `corrections.sqlite`, the frame cache and backups outside the project. The dashboard accepts local edits. LAN clients and the dedicated loopback editor on port 8791 need the code. Use the HTTPS editor for remote access. Only the review service goes through the temporary tunnel. The public URL can change when that service reconnects after a restart. Stop the public link with `systemctl --user stop breakaway-review-link`. The review services are transient and the corrections are persistent.

From Training, rebuild the frame cache with the OpenCV environment using `python prepare_review.py /tmp/rymotion ~/.local/share/breakaway-review/frames` if the source files remain available. Run `node test_review.cjs` for an isolated edit test with a temporary database. The test requires the cached frames and Chrome.
