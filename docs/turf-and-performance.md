# Foundry Park turf and uniform wear

[Compare clean paint with one or eight slides](field-review.html) · [View wet mud at grass level](screenshots/Foundry/GameDay/FieldReview08.png)

## Trying it in practice

Launch `"./Play Rushyard.sh"` for standard wear. Add `-WetField` to increase soil transfer, or `-CleanField` to disable both tracks and garment wear. The same flags work with `"./Play 8v8 Practice.sh"`. Wetness changes presentation only. It does not change running speed, cleat friction, ball physics or weather. F8 shows live frame timings.

## What touches the field

The paint texture starts free of dirt. Mower lines, lighting variation and grain stay. Each player samples fourteen points from the final pose after foot placement, contact and recovery blending. Each heel and toe has its own height check. Knees, hips, shoulders, elbows, chest and waist use approximate distances from the bone to the surface of the pads. A player in the air leaves no new path. A lifted limb, new player, snap or sudden position jump breaks the previous path.

A foot rolls from heel to forefoot. The cleat axis determines where each pad lands, with two rows of studs. Sliding across the sole cuts deeper grooves than sliding along its length. A resting player does not keep excavating the turf. Each dragging joint sweeps its own narrow track, so a turn leaves a bend and a shoulder roll can leave two separate marks.

The field stores temporary pressure, persistent shear and two components of travel direction in one 4096 × 2048 texture. One sample spans 2.75 cm. A fully pressed patch relaxes over roughly 9.4 seconds. Lower loads clear sooner. A second, permanent channel records exposed soil until the next match. The main pitch uses an 896 × 464 grid. Deep cuts lower the grass by up to 17.85 mm and lift a continuous lip by up to 9 mm. The end zones and white border use shading. The height change is visual and leaves the physical playing surface level.

The [Brown Mud 03 material](../art/Arena/mud/CREDIT.md) uses matching 2K color, normal and surface maps. Wetness follows the depth of the wear, with the strongest reflections in compressed channels. The same damage mask crosses painted numbers, goal lines and field art. The scrimmage line, first-down guide and routes have separate geometry 3–5 cm above the turf. They stay legible over a worn patch.

The contact pass collects about 1.7 cm of motion at a time. The first ground sample recovers the fraction of the step after the foot lands. A large vertical discontinuity resets the sample. A stationary pose never keeps digging.

Only active pixels need recovery. Updates are grouped into small rectangles within 512-pixel tiles so separated players don't force an upload of the entire area between them. The field costs 32 MiB for each uncompressed copy on CPU and GPU. The uniform atlas adds 1.875 MiB on each side. These sizes exclude intermediate buffers and engine bookkeeping.

## How a stain follows a player

A grounded joint projects its contact and slip back into the original model pose. Each of the 20 roster slots owns a 128 × 192 cm area with separate front and back channels for grass and wet soil. Marks have tapered tails, breaks and grain. The sleeve, jersey and pants move with the player, with blending at the side seams. Lettering, trim and helmets stay clean. A hip hitting the field no longer stains both knees. Elbows leave ground marks only. New matches clear wear and running practice retains it between reps.

[Brock Purdy's game-worn jersey and matching photograph](https://scpauctions.com/brock-purdy-game-worn-49ers-jersey/) informed the uneven green rubs and legible numbers. [Deegan Kosen's interactive grass breakdown](https://deegankosen.com/interactive-grass-shader) shows how to store motion direction and a recovery time in a texture. This implementation derives both from separate contact points, with a persistent shear channel. [Epic's material inputs guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/material-inputs-in-unreal-engine) covers normals and world position offset.

## Verification

Run the editor test `Rushyard.Field.ContactTrails` for airborne, resting, turning, reverse movement, heel roll, teleport, snap separation, sideline crossing and reset checks. Compile `tools/turf-rut-test.cpp` and `tools/kit-wear-test.cpp` as C++20 to test wear and transfer. The flag `-TurfAudit` logs the loads and distances in a live game.

The development build has an isolated inspection camera. Run `"./Play Rushyard.sh" -FieldReview -UseFixedTimeStep -FPS=30 -unattended -nosound -RenderOffscreen -UserDir=/tmp/ry-field` and then `python3 tools/arena/check-paint.py /tmp/ry-field/Saved/Screenshots/Linux` with NumPy and FFmpeg available. The same camera looks at a fresh stripe, a single reproducible slide and seven more offset slides. The check measures how much of the visible paint was lost and verifies that the digital guide remains visible. These repeated paths are controlled test inputs, separate from gameplay.

Run `FOUNDRY_WEAR_ONLY=1 bash tools/arena/import.sh` to import the mud maps and rebuild the field, perimeter, end-zone and garment materials. Build the editor with `bash tools/ue-build.sh` and package with `bash tools/package-linux.sh`. Both field layouts use Builds/OneHit.

The timing tables below predate the wet turf and concourse revision.

## Measured cost of the contact rewrite

These runs used the Ryzen 5 3600 and RTX 3080 at 1600 × 900 with offscreen Vulkan, no FPS cap and no video capture. Each row is a single run. Small differences can be normal run-to-run variation. A lower frame time is better.

| Workload | Earlier FPS | New FPS | Earlier 95th percentile | New 95th percentile |
|---|---:|---:|---:|---:|
| 14 players, 900 timed frames | 178.19 | 174.57 | 7.36 ms | 7.89 ms |
| Throwing practice, 3083 timed frames in new run | 145.09 | 143.82 | 13.32 ms | 13.31 ms |
| Active contact, 1355 timed frames in new run | 108.89 | 108.38 | 13.89 ms | 13.83 ms |

The new 14-player run with wear disabled reached 191.71 FPS and 6.64 ms at the 95th percentile. Disabling wear removes both field updates and the garment material. It leaves the pitch geometry in place. At the 99th percentile, the new build took 16.73 ms for 14 players, 18.81 ms for the throwing drill and 21.89 ms in active contact. The slowest frames can still miss the 16.67 ms budget for 60 FPS.

The comparison clip uses the same 298 logged pose samples in both takes. The wet close-up uses a separate tackle away from the midfield paint. The camera stays on the contact area as the athletes stand, so the player heads move out of frame. Both clips play a 60 Hz scripted test at 30 frames per second.

## Earlier rendering benchmarks

The following measurements are from the previous version with a 2048 × 1024 field mask. [Watch the previous tackle](screenshots/Foundry/Turf/Marks.mp4).

## How the timings were taken

The test machine has a Ryzen 5 3600 and a GeForce RTX 3080 with 10 GB VRAM. These are uncapped, offscreen Vulkan SM5 Development builds at 1600 × 900 with VSync off. No screenshot or video recording ran during the timed samples. The figures show throughput on this machine. Desktop presentation, the compositor and display latency are outside this test. The launchers for practice and full games still request 60 FPS. A 60 FPS frame has 16.67 ms to finish. Press F8 to display the live frame rate and Unreal's thread timings.

The 14-player benchmark uses 120 warmup frames and 900 timed frames of runs and passes with the normal game camera. It does not launch the external contact worker. The separate route test uses ten scripted drills, including tackles, with the real worker connected. That test uses one simulation step per frame and measures elapsed wall time. We discard the first 119 frames. Each run can produce different catches and time spent in contact. FPS is total frames divided by elapsed time. Percentiles use milliseconds per frame, so lower is better.

## Isolating the bottleneck

| 14-player test on original build | Mean FPS | 95th percentile in ms |
|---|---:|---:|
| Original | 123.93 | 11.63 |
| 55% render scale | 133.98 | 10.01 |
| Shadows off, diagnostic only | 170.44 | 8.22 |
| Two shadow cascades, 1024 resolution and quality 3 | 149.38 | 9.13 |
| Occlusion queries off, diagnostic only | 128.21 | 10.84 |
| Three buffered occlusion queries | 133.83 | 9.91 |

Shadows mattered much more than pixel count here. The shipped adjustment keeps the output resolution and two cascades concentrated within 62 m of the camera, with one shadow-casting sun and a cool fill. It disables screen-space reflections and allows more buffered visibility queries. Watch for a delayed appearance of distant objects during a fast camera cut. In Unreal's CSV profiler, the median render-thread time went from 6.08 to 4.11 ms, GPU time from 5.21 to 4.01 ms and game-thread time from 2.70 to 2.51 ms on the first pair of field tests. The threads overlap.

Contact needed a separate CPU investigation. The original controller profile spent substantial time converting matrices joint by joint. The batched conversion grouped equal rotation orders and produced identical output on 360 randomized two- and three-body comparisons. The local microbenchmark fell from 1.76 to 0.39 ms for two athletes and from 1.78 to 0.43 ms for three. Filtering the MuJoCo contacts in arrays also avoids Python work for unrelated collisions. Network weights, physics steps, grip thresholds and injury mechanics are unchanged. Original CPU inference averaged 93.23 FPS across the route test versus 101.29 using CUDA. Removing the controller entirely reached 169.59 FPS but also removed the active contact behavior.

## Packaged results

| Workload | Mean FPS | Median ms | 95th ms | 99th ms |
|---|---:|---:|---:|---:|
| Original field, first run | 123.93 | 7.47 | 11.63 | 21.38 |
| Original field, repeat | 127.92 | 7.53 | 10.51 | 16.76 |
| Updated field with wear | 158.06 | 5.92 | 8.30 | 17.81 |
| Updated field with wear, repeat | 159.80 | 5.98 | 8.37 | 14.31 |
| Updated field, clean | 160.02 | 5.91 | 8.14 | 17.46 |
| Original routes, 3,083 frames | 101.29 | 8.47 | 17.39 | 25.03 |
| Updated routes, 3,083 frames | 131.46 | 5.77 | 14.88 | 20.13 |
| Original active contacts, 1,361 frames | 80.24 | 11.46 | 18.36 | 29.46 |
| Updated active contacts, 1,281 frames | 100.52 | 8.37 | 15.83 | 22.45 |

Wear is within about 2 FPS of the clean run here. Run-to-run scatter is large enough that this is an estimate. The remaining worst frames exceed a 60 FPS budget. A useful next test is to time inference, socket waits and the eight simulation substeps independently during two consecutive collisions. If inference dominates again, test persistent model buffers before reducing the solver rate. Compare hit timing and player recovery on identical packets.

## Reproducing the tests

Run `python3 tools/field/profile_game.py` from the project root with the game closed. This runs the installed builds, writes logs in `~/.cache/rushyard-athlete/frame-times` and leaves launcher settings alone. Use the project's field Python environment for `tools/field/test_batched_motion.py` and `tools/field/test_coverage_pressure.py`. To regenerate the stain source maps use `tools/arena/wear.py`. The material graph is in `tools/arena/import.py`, and mask updates and transfer rules are in `Unreal/Rushyard/Source/Rushyard/TurfWear.cpp`.

The profiling approach follows [Epic's real-time rendering guide](https://dev.epicgames.com/documentation/unreal-engine/guidelines-for-optimizing-rendering-for-real-time-in-unreal-engine?lang=en-US). The grass combines [material vertex offsets](https://dev.epicgames.com/documentation/en-us/unreal-engine/material-inputs-in-unreal-engine) with [asynchronous texture-region updates](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/Engine/UTexture2D/UpdateTextureRegions?application_version=5.5).
