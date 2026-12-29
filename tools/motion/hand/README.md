# Hand-keyed performances

Open [the complete list](../../../AnimationLibrary/hand/Motions.md) or [the viewer](../../../AnimationLibrary/hand/index.html). Both the old lab and the new clips remain available. These are standalone editor sequences. Selecting plays in normal matches still uses the existing match system.

## Preview in Unreal 5.9

Run `./"Play Handmade.sh" TK01` from the repository root. Substitute any motion ID. The launcher uses the editor in game mode. Space pauses, the arrows step, S cycles speeds and V changes the camera. Escape closes it. The default is TK01. For a recorded series supply IDs joined by plus signs followed by `-HandRecord -RenderOffscreen -unattended -nosound`. This writes Key0000.png onward in the Unreal screenshots folder, so preserve any prior capture first.

In the editor, open Content → AnimationLibrary → Handmade. The sequences share the existing SK_AthletePro skeleton. For synchronized takes place each participant at the same transform and start together. Leave root motion extraction off. Supporting roles have their own assets. Football positions are separate world-space tracks under Content/Data/HandBall. The launcher draws those automatically. The field is a common review stage. Board and prop interactions are mimed where the review stage lacks the appropriate prop. XR entries are external impact poses and transitions. Internal scans are separate from character animation.

## What the review covers

Each group uses reusable named poses plus per-action choreography. The source keys use metres, positive X forward and positive Y left. The compiler converts these to Unreal centimetres with positive Y right, maintains skeletal lengths, interpolates each channel with shape-preserving cubic curves, adjusts foot support and curls fingers near the ball. Support estimates use ankle and toe height, facing and root velocity. Intentional slides and glides can be hard to distinguish. These are kinematic sequences. Grips, multi-body collisions and cloth are not physically constrained throughout a take.

The first pass used local practice and game recordings, event notes and measured tracks. A different reviewer inspected each group using strips of the original film, the source skeletons when visible and samples of the new motion. They labeled each motion and made a second set of fixes. The film extracts overlap, and many actions share a reference. Some actions have no direct counterpart. The browser displays derived 2D measurements, not copies of the broadcasts. Original study files were in /tmp/rymotion when authored. The measured tracks live in art/MotionLab/Tracking.zip, ShuttleTracks.zip and Training/references/skills/football.json. The analysis can be regenerated from those without the original videos. Use refs.py with group names to regenerate local film contact strips if the source recordings remain available.

The numeric check pairs frames by normalized progress, skipping low confidence joints below 0.4 and admitting frames with both shoulders, both hips and at least eight of twelve measured joints. It compares shoulders, elbows, wrists, hips, knees and ankles on the first participant. It subtracts the hip midpoint, divides each take by its median projected torso length and selects one horizontal viewing angle per take, in five-degree steps. A point passes within 0.2 torso lengths. A frame passes when every eligible joint passes. Heel and toe points appear in the reference viewer where available but are outside this twelve-joint statistic. by-frame.csv reports frame numbers for both sources and mean errors in torso lengths. Repeated excerpts, occlusions, mismatched actions, camera movement and differences in who leads the shot limit interpretation. The same reference was used for posing and comparison. The metric is a fit diagnostic, not independent proof of realism.

The saved-track check has a different purpose. A fresh Unreal process reopens every sequence, checking its skeleton, rate, key count and every local transform against the compiled data at Unreal tolerance 0.002. audit.py independently reconstructs world positions from the binary keys and checks the exported browser data within 0.1 mm. This does not validate packaged animation compression.

## Second pass

The viewer's **Previous pass** control draws the earlier skeleton in orange using the same time, world origin and camera. **Film angle** selects the fitted direction for the lead player. The dashed overlay uses archived, millimetre-rounded joints from `first-pass.json.gz`. The original group files still contain the first set of author poses.

Ten single-player takes have additional angle curves in `refined.json`. The optional offline script `fit.py` regenerates these with CPU PyTorch using the measured frames, authored angles, limb lengths, movement smoothness and contact constraints. No training or learned runtime is involved. Several windows overlap. A closer fit to these views does not prove the poses are right in depth. The sprint MV05 keeps its previous curve. The other actions go through an offline pass for cleat contact, knee stability, pad and helmet spacing. TK01 through TK05 also solve the defender's hands toward selected points on the carrier.

[Pass comparison](../../../AnimationLibrary/hand/pass-review.csv) covers all 582 actions. Drift is the sum of horizontal travel in metres between consecutive low-foot frames with the pelvis above 55 cm and the ankle or toe sole within 3.5 cm of the ground. Samples count qualifying foot intervals. This includes intentional dragging. Peak is the sum across actors of their largest frame-to-frame change in joint displacement in metres per frame squared. Overlap counts player-pair frames with helmet centres less than 27 cm apart. These approximations do not detect all mesh collisions. Below counts actor frames with either sole over 1 mm below the surface. Matches counts frames that pass the existing projection test.

[Watch both passes](../../../AnimationLibrary/hand/before-after.mp4) or [watch the full second reel](../../../AnimationLibrary/hand/reel.mp4). To rebuild the comparison from raw captures, put each frame sequence in a folder named for its ordered IDs joined with plus signs. Run `paired_reel.py PREVIOUS_FOLDER CURRENT_FOLDER`. It selects their common motions and keeps identical frame numbers in lockstep at half speed.

## Rebuild

Run the following in the project root using a new temporary directory. The editor-only import hook is added to the copy. It never replaces the game's Motion Lab.

```bash
set -e
py="$HOME/.cache/rushyard-athlete/training/venv/bin/python"
d=tools/motion/hand
tmp=$(mktemp -d)
project="$tmp/Project"
ue="$HOME/UnrealEngine-5.9/Engine"
python3 "$d/bake.py" "$project"
bash "$ue/Build/BatchFiles/Linux/Build.sh" RushyardEditor Linux Development "-Project=$project/Rushyard.uproject" -WaitMutex -NoHotReload
"$py" "$d/build.py" --bins "$project/Saved/KeyData"
"$py" "$d/refs.py"
args=("$project/Rushyard.uproject" -YardAudit -nullrhi -unattended -nosound -stdout -FullStdOutLogOutput -NoSplash -nop4 -NoCrashDialog -NoCrashReports -game)
"$ue/Binaries/Linux/UnrealEditor" "${args[@]}" > "$tmp/bake.log" 2>&1
"$ue/Binaries/Linux/UnrealEditor" "${args[@]}" -VerifyTakes > "$tmp/check.log" 2>&1
"$py" "$d/audit.py" "$project/Saved/KeyData" --log "$tmp/check.log"
"$py" "$d/compare.py" --write
"$py" "$d/publish.py" "$project" "$tmp/check.log"
```
