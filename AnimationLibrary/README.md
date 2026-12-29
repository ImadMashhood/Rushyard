# Breakaway animation library

Open [index.html](index.html) in a browser. The complete library works from disk. The [local preview](http://127.0.0.1:8788/) can also be started with `python3 tools/motion/library/serve.py` from the project root.

## Hand-keyed movements

[Browse all 582 actions](hand/index.html) · [Watch the Unreal reel](hand/reel.mp4) · [Half speed](hand/slow.mp4) · [Review results](hand/motions.csv) · [Method and rebuild](../tools/motion/hand/README.md)

The new standalone takes live in Content/AnimationLibrary/Handmade. Run `./"Play Handmade.sh" TK01` for a synchronized editor preview. The original 18 drills below remain available.

## Drills

Each of the 18 Motion Lab drills has a film preview from the existing Unreal recordings and a 3D view of the saved joints. The game samples 144 poses at 60 Hz. Film contains the 72 even-numbered steps. The viewer uses the simulation frame number in both views. Selecting an event between video frames opens the corresponding rig frame. Space pauses, the arrows step, and dragging the 3D view rotates the camera. The grid is spaced one metre apart.

In Unreal Engine 5.9 open **Rushyard** and browse to **Content → AnimationLibrary**. The 28 animation sequences use the existing SK_AthletePro skeleton. They are for review and reuse. The game still uses its original animation logic. No sequences have been retargeted to the separate Breakaway rig.

- A filename begins with the drill number and action. Lead identifies the featured player and Other identifies a supporting player by the original roster index. Start all tracks of one drill together, at the same world transform. The players' relative placement and movement are already in the root keys. Leave root motion extraction off for inspection.
- The first key is at zero seconds and the last is at 143/60 seconds. The browser holds each sample for one tick. The loop repeats the original take, so the last pose can jump back to the first.
- **Bone tracks** downloads the drill's original keyed local transforms and world joint samples in CSV form, together with a separate visibility and transform track for the football. Positions are Unreal centimetres, rotations are XYZW quaternions and scales are unitless. The field origin is the initial horizontal location of the lead actor. Only visible actors are included. The helmet, jersey numbers and ball can use separate components in the live game.
- The 3D view draws joint locations, with orange for the ball. This is a pose inspection view. See Film for the original rendered uniforms, lighting, camera and overlays.

All 28 assets were loaded in a fresh Unreal process and compared against the original drills at every key for all 56 imported skeleton nodes. This checks the saved editor tracks. It does not measure realism or runtime compression.

## Training and plays

Gen 5.5 includes 172 recorded lane samples across three drills through round 169. The selected acceleration test is round 15, and the selected braking test is round 114. A score covers the whole eight-runner test. Only the recorded lane is visible. These 23-point tracks contain positions in metres. No joint rotations have been inferred. The five Gen 5 pace checks saved only X and Z, so depth is zero in the exported side views. The older four generation reviews and three plays are film only.

All data is local. The library is a snapshot and will not change when training resumes.
