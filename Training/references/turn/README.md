# Failed dropkick reference

I reviewed the publicly shared [wrestling demonstration](https://tenor.com/view/spinebuster-gif-6726829823293352768). It shows the lift and the rotation from the audience. The camera is wide, the subjects overlap and the ropes obscure parts of the movement.

I ran the local NVIDIA GEM-X pipeline on the first 29 frames at the original 10 Hz. It estimated 77 joints per person. Frames 6–9 show the approach and loading, 10–14 the lift, 15–18 the turn and 19–20 the descent. The supporting player's legs are hard to see at frame 16, and neither pose is reliable enough for precise hand placement on impact. The game retimes the filtered elbow and knee flexion from frames 6–19. The rest of the action is original to the football drill.

The [current counter](../../releases/tackle-01/CatchDrive.mp4) keeps the runner on the line of approach. The defender’s legs pass outside as the carrier reaches for the waist. The drive starts on step 18 and releases from the pose at step 34. MuJoCo takes over the last part of the fall with passive limb motors, damping and neck support. The first grounded contact ends the play and marks the defender injured for this attempt. The runner retains possession.

The two-actor estimator is in [extract.py](../../../tools/field/tackle/extract.py). The [curve fitter](../../../tools/field/agility/bake_slam.py) averages both sides using the detector confidence and fills missing angles from their neighbors. The [result](../../../Unreal/Rushyard/Source/Rushyard/SlamData.h) is compiled into the Unreal drill. The source video and detector weights are not bundled with the game.
