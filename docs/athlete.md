# Rushyard • Physical contact

[Watch five runs at half speed](screenshots/Pro/ContactLab.mp4) or launch **Play Contact Lab.sh**. The first run starts head-on. The next two have different entry angles. The fourth run repeats the third approach with a spin after contact. The last drill starts one step before a full-speed collision. All four use the game simulation.

## Try it

Use **1 / 2 / 3** to select a left, straight or right approach. **4** starts the full-speed collision. The drill repeats every two simulation seconds. Hold **A / D** to change the runner's path. Tap **Z** to spin or **C** to shove while the first defender is wrapping up. **X** attempts a hurdle before contact. **Space** switches between normal and one-third speed. **R** restarts and **Esc** returns to team selection.

Press **B** to replay without learned responses. This isolates what the small CPU model adds. Both modes use the new off-center momentum, angled falls and stance correction. In the film, the two upper-body readouts are the predicted forward and right offsets in the original contact frame. The green bar indicates remaining grip balance.

## Heavy tackles in Foundry Park

The [Gen 5.7A export](../Training/impact_export.py) samples the paused round 9 policy and the ProtoMotions tracker in MuJoCo. It records matched strides with and without four ticks of chest force. A second, small CPU network fits 256 pairs and is evaluated on 64 held-out pairs. The [validation report](../art/Athlete/ImpactValidation.json) compares eight movement changes at 30 Hz before game blending. All trials use a single 4 m/s reference. This is a check against the simulated teacher. Accuracy against filmed tackles and other running speeds remains unmeasured. The original checkpoint failed one of its eight upright tests, so the game uses only early motion from it.

At first contact, the game projects relative velocity onto the contact direction and accounts for each player's leverage. For upper-body contacts it blends the additional response in between 8 and 14 effective yards per second. Both athletes use their own heading and estimated foot phase. Chest and pelvis displacement feed the balance calculation directly. Head movement, shoulder turn and free arm motion carry through the start of the fall. The same controller retains ball attachment, hand constraints, foot placement and the procedural landing. Low tackles still use the original model.

The [impact rules](../Unreal/Rushyard/Source/Rushyard/Impact.inl) assign the runner a fictional consciousness score once a tackle is confirmed. They consider the direction and strength of the hit, a second defender, predicted head motion relative to the chest, lost support, rotation and recent hits on the same roster ID. The penalty for prior hits drops four points per snap. The score only affects this play's response, recovery and the existing match condition system. It has no medical interpretation.

| Score | Response |
|---|---|
| 61–100 | Alert, braces and gets up normally |
| 21–60 | Dazed, weaker brace, slower get-up and reduced speed |
| 0–20 | Knocked out, stays down, no post-play attack or boost, automatic substitution when a reserve is available |

To rebuild from the saved checkpoint and check that C++ matches the exported model, run these from the project root. No training service runs during play.

```bash
PYTHONPATH="$HOME/.cache/rushyard-athlete/proto" "$HOME/.cache/rushyard-athlete/training/venv/bin/python" Training/impact_export.py /tmp/impact-samples.npy
g++ -std=c++20 -O2 tools/impact-test.cpp -o /tmp/impact-test && /tmp/impact-test
g++ -std=c++20 -O2 tools/season-test.cpp -o /tmp/season-test && /tmp/season-test
```

## What's driving the motion

The [pretrained anatomical SOMA tracker](https://github.com/NVlabs/ProtoMotions/blob/ad3be4df7d0841c30d2cb1e26d2a60262ce43b6d/data/pretrained_models/motion_tracker/anatomic_soma_bones_fsq/MODEL_CARD.md) ran in MuJoCo on the CPU during development. It passed the ten reference clips in its built-in [evaluation](../art/Athlete/Teacher.txt). The teacher tracked the same movement with and without horizontal pushes. Each of ten start frames used two body regions, three strengths and twelve angles. A push lasted 100 ms. Each trial recorded 18 observations at 30 Hz.

A small neural network learned the changes in neck position relative to hips, pelvis height, both feet relative to hips and arm spread. The [validation report](../art/Athlete/Validation.json) measures absolute error by coordinate before game-specific limits and blending. The 72 reserved trials come from a different start in a jog also used for training. The 95% real-footage target remains open. These results establish neither full-body tracking quality nor tackle accuracy.

The game estimates foot phase, speed and hit intensity from the live match. It evaluates the network during the first 600 ms of a response. The projected body displacement and available support change the time before balance gives out. An angled hit preserves a turning component of velocity. Leg placement, arm spread, torso lean, grip direction and the fall vary with the hit. Grips, eligibility to escape, contact force scaling and the final fall still rely on gameplay rules. The system does not run a complete 52-axis physical humanoid, learned grip policy or competitive self-play.

[Foot support](../art/Athlete/FootSupport.json) checks for an unloaded stance during live contact. The [contact audit](../art/MotionLab/PadAudit.json) covers torso and head spheres. Limbs can intersect, especially on fast hits, and feet can slide horizontally. A cleat can lift as a fall begins.

## Runtime and portability

The game evaluates the exported linear layers and rectifiers directly in C++ with stack buffers. Every hardware preset uses the same values and fixed 60 Hz game clock. The ONNX export is a separate reference for parity testing. No training software, network service or vendor GPU backend is used by this controller. [Model notice](../art/Athlete/NOTICE.txt) and [license](../art/Athlete/LICENSE.pdf) accompany the weights.

The performance launcher selects Vulkan SM5 on Linux and 1080p output with a requested 85% internal resolution, lighter shadows and no hardware ray tracing. Run the following from the workspace to repeat the rendered test. It uses the normal camera and a scripted sequence of five run/pass plays with 14 players. It skips 120 warmup frames and reports 900 frame intervals. Run it on the intended hardware before claiming a minimum requirement.

```bash
./"Play Rushyard - Performance.sh" -YardPerf -RenderOffscreen -unattended -nosound -NoVSync -stdout -FullStdOutLogOutput
```

### Local measurements

Fedora 44, Ryzen 5 3600, RTX 3080, Unreal 5.9 Linux Development package. The benchmark renders offscreen with VSync disabled and advances one 60 Hz simulation step per rendered frame. Each timed run recorded four wraps and 633 model decisions. Frame times include rendering and simulation. The test excludes startup, menus and replays. [Selected log lines](../art/Athlete/Benchmark.txt) include the exact arguments.

| 1920 × 1080 output | Average FPS | Median ms | 95th percentile ms | 99th percentile ms |
|---|---:|---:|---:|---:|
| Performance, precaching enabled, run 1 | 74.55 | 12.45 | 23.73 | 38.10 |
| Performance, precaching enabled, run 2 | 74.41 | 12.65 | 23.02 | 33.57 |
| Performance, precaching disabled, run 1 | 155.63 | 6.16 | 9.52 | 11.41 |
| Performance, precaching disabled, run 2 | 151.20 | 6.32 | 9.69 | 12.19 |
| Packaged performance launcher | 149.23 | 6.42 | 9.90 | 16.17 |
| Default effects, 100% requested, precaching disabled | 146.89 | 6.66 | 9.25 | 11.98 |

Both packaged launchers now use Vulkan SM5 with pipeline precaching disabled. Unseen effects may hitch on first use. Repeated runs can benefit from cached data. The 60 FPS goal on a GTX 1080 still needs a hardware test.

Mesa llvmpipe completed the 18-drill audit and rendered team selection through the first snap at 192 × 108 with reduced settings on SM5. The initial software SM6 launch crashed and a larger SM5 run timed out. This verifies a software Vulkan path only. Physical AMD and Intel GPUs remain untested. A scan of 12 packaged Linux binaries found no direct NVIDIA, CUDA, Python, PyTorch or MuJoCo imports.

## Reproduction from source

Use Python 3.12 on Linux for the optional training recipe. It stages a pinned ProtoMotions revision and verifies both large files against Git's recorded digests. The cache defaults to ~/.cache/rushyard-athlete. The project retains the trained model and test vectors. Regenerating the model requires rebuilding Unreal.

```bash
bash tools/athlete/measure.sh
g++ -O3 -std=c++20 tools/athlete/check.cpp -o /tmp/rushyard-parity
/tmp/rushyard-parity
bash tools/motion/audit.sh >/tmp/rushyard-audit.log 2>&1
python3 tools/athlete/support.py /tmp/rushyard-audit.log
bash tools/athlete/video.sh
bash tools/package-linux.sh
python3 tools/athlete/check-runtime.py
```
