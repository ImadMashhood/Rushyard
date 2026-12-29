# Rushyard field audio

[Watch 7v7](../../docs/audio/GameDay.mp4) · [Contact test](../../docs/audio/Contact.mp4)

The Rushyard HUD samples gameplay and final player poses once per rendered frame. [FieldMix.cpp](../../Unreal/Rushyard/Source/Rushyard/FieldMix.cpp) maps changes in the simulation to 85 imported Sound Waves. The system is shared by the main game, run practice, passing practice and the fourth-down sequence. A separate random stream varies takes and pitch without changing the play.

- **Stands** and **Surge** overlap with independent attack and decay. They duck during loud hits, slow motion, QTEs, callouts and the injury sequence. Distinct stereo reactions cover near misses, catches, changes of possession and scores.
- **Field mics** place mono clips at the actor’s world position, with distance attenuation. The carrier and controlled player have priority. Plant edges and stride crossings produce cleat sounds. Movement, proximity, airborne poses and a per-runner cooldown limit step stacking.
- **Ball** cues distinguish the snap, mesh handoff, release, spin in flight, glove catch, swat, wall bounce, fumble, recovery and turf skips. Release pitch follows the pass type in passing practice.
- **Contact** separates movement, pad contact, effort, ground impact and whistle. Signature moves have a separate slow-motion lead-in. Their hit comes from the release or the contact beat of the move. Standard collisions use the existing wrap and physical-pair states.
- **Interaction** covers team and route selection, draft, playbook, pause, contest start, pulse and tap feedback. Quick stadium callouts are samples. There is no running commentary or music track.

## Adjusting levels

Append any of these optional arguments to the launcher. Each defaults to 1 and clamps to the range from 0 to 1. The settings apply for that launch.

```bash
"./Play Full Game.sh" -MixMaster=0.9 -MixCrowd=0.65 -MixField=1 -MixUI=0.7
```

## Sound sources

Step0 through Step4 use five cuts from BigSoundBank’s [Running in the tall grass](https://bigsoundbank.com/running-in-the-tall-grass-s1844.html), CC0, recording 1844. The local source is converted to 16-bit mono PCM.

The original sound design uses seven generated Sound takes in [art/Sound/Source](../../art/Sound/Source) covering the stadium bed, cheer, groan, referee and field sounds, pad hits, nonverbal exertion and air horn. Retain the original WAVs. The fixed-seed build applies filtering, transients, air movement, low-frequency impact layers, short stadium reflections, timing, pitch and looping edits. The exported clips live in [Bank](../../art/Sound/Bank). They are baked into the Unreal package, with no runtime network or generation dependency.

The 55 downloaded effects come from the [Open Game SFX Index](https://github.com/Mcamento8/open-game-sfx-index/blob/34bbe8b525b5ceff3804915ea745532af11f6055/SOURCES.md). The index identifies these packs as CC0. The [inventory](../../art/Sound/Source/cc0.json) pins the revision and records each relative path and SHA-256 digest.

- Kenney — [Impact Sounds](https://kenney.nl/assets/impact-sounds), [Interface Sounds](https://kenney.nl/assets/interface-sounds), [RPG Audio](https://kenney.nl/assets/rpg-audio) and [Voiceover Pack](https://kenney.nl/assets/voiceover-pack).
- Ogrebane — [Battle sound effects](https://opengameart.org/content/battle-sound-effects), three swishes.

## Rebuilding and verifying

From the repository root, with Unreal Engine 5.9, FFmpeg, NumPy and SciPy installed, run the following. Collection is optional if the original CC0 files are present.

```bash
source tools/field/env.sh
"$py" tools/audio/collect.py
"$py" tools/audio/mix.py
bash tools/ue-build.sh
"$HOME/UnrealEngine-5.9/Engine/Binaries/Linux/UnrealEditor" "$PWD/Unreal/Rushyard/Rushyard.uproject" -run=pythonscript -script="$PWD/tools/audio/import_bank.py" -unattended -nullrhi -nop4 -nosplash
"$py" tools/audio/check.py
```

Recook and stage after reimport. For a private mixer capture, use the game executable with `-YardFullGame -YardSeven -UseFixedTimeStep -FPS=30 -DeterministicAudio -RenderOffscreen -SoundAudit -SoundPreview=436`. Choose a fresh saved directory for each test. The game records the master submix in Saved/BouncedWavFiles/RushyardMix.wav and screenshots named Mix00001.png onward. Add `-MixOnly` for audio without PNGs. The deterministic device on this build advances by 1/30 second per rendered frame. Use 30 fps for synchronized preview work. These test options cause the game to exit after capture. They are off by default.

Pass a directory containing the corresponding ue.log and RushyardMix.wav to check.py to check cue loading, variant repeats, expected events and mix headroom.
