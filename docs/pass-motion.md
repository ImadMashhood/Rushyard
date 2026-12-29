# Passing and contact review

[Open the film room](pass-angles.html) locally or open `/angles` on the replay server. The review uses Houston and Indianapolis in the Unreal game. Three staged drives isolate the passer, receiver and relevant defenders. Each view cuts from passer to target during flight. Both recordings use identical camera placement, cuts and fixed simulation steps. Only the revised build has the new animation work.

| Play | Release | Catch | Wrap | Whistle | Recommended view |
|---|---:|---:|---:|---:|---|
| Crossing route | 35 | 52 | 73 | 97 | Trail for hand position, high corner for the side wrap |
| Backfield outlet | 37 | 65 | 73 | 89 | Sideline for the low catch and front contact |
| Deep under pressure | 37 | 96 | 101 | 118 | Trail for the high catch, high corner for pursuit |

The table uses one-based frames within each play, matching the viewer. The logs count from zero across the whole reel. Whistle marks the dead-ball decision. The bodies continue moving afterward. Each MP4 plays 60 simulation samples per second at 30 video frames per second. The page offers quarter, half and full game speed. The in-video 0.5x label describes the original encoding.

## Film study

I used the project's existing football film and annotations. These are different plays viewed from different directions. The references do not provide synchronized camera pairs for 3D reconstruction.

* In the Combine footage, frames 14228, 59779, 60270 and 58547 show front, profile, elevated and rear catches. I inspected the approach, contact, and the following three and seven source frames. The front catch stays near shoulder level for the first beat. The profile catch folds into the stride. The high grabs travel farther before the ball can be protected. The new reach starts earlier. Elbow flexion and the final tuck follow distinct curves driven by actual catch height. The ball leads moving gloves on open passes and its rotation settles through possession. Bank passes keep the existing wall timing.
* Throw windows around 55982 and 120170 show the loaded hand near the head and the follow-through moving across the body. The QB now carries the ball higher while scanning, throws through a higher slot and finishes farther across the torso on deep passes. The existing pressure response still runs at release.
* In Army Football B-Roll 2, frames around 3024, 2389, 2126, 4989 and 4792 cover pressure, trailing contact, a low attempt, a pursuit angle and a sideline miss. The defender now lowers the pads and leads with the near arm based on closing speed, time to contact and projected separation. A miss can leave the defender reaching. The game still resolves the wrap, yardage and down.

Frame numbers refer to the local source files in the existing film index. The timing curves are authored interpretations of the footage. No new training took place.

## Checks and limits

| Diagnostic | Before | Revised |
|---|---:|---:|
| Mean absolute throwing wrist height error | 11.307 | 8.985 |
| Mean absolute receiving wrist height error | 26.878 | 13.863 |
| Farther palm to ball center on first possession in the standard drill | 9.98 cm | 8.54 cm |
| Largest joint step across 18 drills | 41.92° | 41.95° |
| Steps over 45° out of 2,556 | 0 | 0 |

The wrist comparison uses the existing standard right-pass drill against four reference events excluded from fitting. It uses a projected 50-unit torso, a window of five source frames on either side of each event, 14 of 22 usable throw readings and 44 of 44 usable catch readings. Hand blur, projection, different throws and approximate event timing limit this check. It measures one vertical component. It cannot establish whole-body accuracy. The heel and toe probes stayed above the field in all 18 drills. Palm proxies cannot rule out fingers clipping the ball. The tackle review is visual. The hand checks do not score tackle realism.

[Play timing and palm checks](pass-trace.json) · [Detailed wrist and continuity results](pass-results.json)

## Repeat the check

Run `tools/motion/lens-preview.sh` from a built Linux package in the project. It records a fresh set under `outputs/angles` and verifies that switching cameras preserves the simulation and grip traces. To compare with an older capture, place its corresponding current-1.log through current-3.log alongside the new logs and rerun `python3 tools/motion/lens_check.py outputs/angles`. The baseline videos here are retained separately from new renders. The fixed cues also have a portable test in `tools/motion/lens-test.cpp`. The standard lab uses `-YardAudit -nullrhi` with the existing air_check, air_holdout, blend_check and sole_check tools.
