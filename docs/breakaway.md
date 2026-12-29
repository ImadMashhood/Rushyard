# Breakaway · AFD South

[Watch the drill](screenshots/Field/Breakaway.mp4) · [Formation](screenshots/Field/Formation.png) · [Runner](screenshots/Field/Runner.png) · [Blender rig](../art/Field/Field.blend)

From the NFL Rush directory run `./"Play Breakaway.sh"`. This launches a separate Unreal Engine 5.9 development project and starts its local movement controller. Opening the .uproject alone leaves it waiting for that controller. Close with Esc to stop both processes. The existing Rushyard game is independent.

| Key | Action |
| --- | --- |
| 1 or 2 | Reset into a left or right sweep |
| Space | Snap, pause or resume |
| A or D | Hold to steer left or right after the handoff |
| R | Reset this play |
| V | Cycle through five cameras |
| T | Toggle one-third speed |
| B | Show the rig |
| P | Cut all motor power until reset |

Try **1**, then **Space**, and let the play finish. Repeat with **D** held from the exchange. Watch who gets to the ball first. The two corners, a safety and a linebacker steer toward the runner's projected path. Three rushers face the left guard, center and right guard. Houston fields two receivers, #7 CJ Round at quarterback, #24 D. Stingy Jr at running back and the three linemen. This drill ends about 0.63 seconds after the runner's pelvis falls below 47 cm, or after 182 control steps. That threshold is a placeholder for a football down rule.

## What runs live

1. [Unreal C++](../Unreal/Breakaway/Source/Breakaway/FieldMode.cpp) sends commands through a loopback socket and interpolates the simulated bodies for display. It also draws the field, HUD and ball.
2. [The local controller](../tools/field/field.py) sets goals for each player using a jog reference, starting poses, hand targets and steering. The full NVIDIA anatomical SOMA FSQ motion tracker receives the simulated state and seven future targets for every athlete. ONNX Runtime runs the batch on CUDA at a target of 30 decisions per second.
3. The graph drives 52 joint controls per player. MuJoCo integrates all 14 players on the CPU in a shared world, with 16 physics steps per decision at the default 480 Hz. The next decision receives the effects of those collisions. A 23-bone rig per player maps the result to Unreal. The feet and toes have separate bones.
4. The ball follows timed targets between center, quarterback and running back. There is no grip, fumble or catch solver. The pretrained tracker follows movement goals. The play calls, pursuit and ball exchange are authored. The players have no learned football strategy or wrap tackles. Pads and helmets can overlap because collision shapes approximate the underlying body.

## Art and provenance

The [original T-pose](../art/Field/Tpose.png) was reconstructed locally with Hunyuan3D 2.1 using [shape.py](../tools/field/shape.py). [Geometry fitting](../tools/field/geometry.py) reduced the source from 331,984 triangles to 55,000 and built the UVs and skin weights. [Blender](../tools/field/rig.py) generated the armature and FBX. [Unreal import](../tools/field/import_ue.py) created the skeletal mesh and team material. All 14 players share one build. The single-view texture projection has seams near the knees and the helmet trim.

The [controller files](../art/Field/Controller/) include the ONNX export, simulator settings, starter motion data and model notices. Sources used locally include NVIDIA ProtoMotions revision `ad3be4df7d0841c30d2cb1e26d2a60262ce43b6d`, checkpoint `motion_tracker/anatomic_soma_bones_fsq/inference_last.ckpt` and `anatomic_soma_bones_seed_mini.pt`. The exporter used the simulation host. [prepare.py](../tools/field/prepare.py) extracted the MuJoCo body and settings from the same checkpoint. The shape pipeline used Hunyuan3D 2.1 revision `cb8965df64dd1b462fd77cbe86d7728e6b2e23ef`. Keep the model, data and asset notices with this local prototype. Distribution rights have not been reviewed.

## Setup and verification

The launcher uses `~/UnrealEngine-5.9` or `UE_ROOT` and the local Python environment at `~/.cache/rushyard-athlete/field/venv`. The current machine reuses CUDA libraries from the existing Pixal environment. To restore an absent environment with its own CUDA libraries, run these commands from the project root with Python 3.12 and an NVIDIA driver installed.

```bash
source tools/field/env.sh
python3.12 -m venv "$FIELD_CACHE/venv"
"$py" -m pip install -r tools/field/requirements.txt
```

Run the physics checks separately from the Unreal input test.

```bash
( source tools/field/env.sh && "$py" tools/field/field.py )
./"Play Breakaway.sh" -FieldInputs -RenderOffscreen -unattended -nosound -stdout -FullStdOutLogOutput
```

[Recorded checks](screenshots/Field/Checks.txt) include export validation, first contact pairs, repeatability and an in-engine keyboard test. The recorded video uses fixed simulation steps with four separately rendered cameras and the project crowd, catch and impact sounds mixed to the events. Its playback rate does not measure live rendering speed.
