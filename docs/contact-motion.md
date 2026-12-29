# Live contact in Rushyard

In a match, the first defender can hold a runner upright. Press the juke, spin or stiff-arm control while balance remains to try to break a single grip. A low diving grip defeats the stiff arm. A second defender arriving from an open angle can remove the escape window. The quarterback can attempt a throw early in a single wrap if still behind the line of scrimmage. Late attempts become sacks if the defender completes the hold.

See [the learned contact controller](athlete.md) for input, comparisons, scope and training details.

## What to watch

Use drill 6, Pursuit, in [the footwork viewer](footwork.html). In the default practice setup the pair makes contact around step 32 and stays upright while losing balance until step 49. The showcase on fourth down keeps its own timing to preserve the filmed camera cues.

* The initial impulse uses relative speed and each player's strength and current form. The tackle spot stays live through the struggle. A slow stalemate can end with both players standing.
* Defender wrists target the runner's animated belt and lower torso. The elbow solve respects arm segment lengths. The second defender aims lower. The hands release as the bodies fall.
* An engaged blocker and rusher share a limited interval of pressure. A rusher rolls the outside shoulder and attempts to clear the edge. A short recovery interval prevents immediate reattachment.
* Coverage uses a cushion to control how long the defender stays square. The safety takes a wider angle than the nearest pursuer.

This is a planar momentum and restraint model with procedural skeleton poses. Shoulder targets are approximate, hands can lose reach, and the system does not solve every mesh collision. It does not yet measure matching to real tackle footage.

## Where the bodies overlap

The defender slides toward the contact side while the assisting player takes the other side. Four spheres follow each player's pelvis, torso, neck and head. The adjustment happens before the hands reach for their targets. It preserves sole height but can slide a planted foot horizontally. The rate limit keeps a player from snapping sideways and allows some overlap on fast hits.

The [audit](../art/MotionLab/PadAudit.json) and [individual readings](../art/MotionLab/PadReadings.csv) compare the deepest overlap of the 16 possible sphere pairs before and after the adjustment on the same step. The readings exclude limbs, clothing and defender-to-defender collisions. They do not measure accuracy against footage.

## Portable checks

Run from the project directory with assertions enabled.

```bash
g++ -O2 -std=c++20 tools/contact-test.cpp -o /tmp/rushyard-contact
/tmp/rushyard-contact
```

The scenarios cover single and assisted wraps, release inputs, a standstill, a low dive, pressured passes, sacks, blocking and recovery. A fixed seed exercises 2,000 other approaches. The reported distance measures the two simulated player centers after 0.12 seconds. Grip accuracy would require separate measurements on the rendered gloves.

## Full-contact match controls

[Watch the fourth-down drill](screenshots/Pro/FullContact.mp4) or [see the controls](../README.md#full-contact). The drill starts with an open lane and a staged matchup. The defender's initial strength is set to 0.84 to keep the runner eligible for a follow-up. After setup the drill sends keyboard events through the same controller path used in ordinary matches. The MP4 mixes the project's existing sound effects against the captured frames.

The simulation runs at 60 steps a second. A short change in playback speed stretches the initial wrap and the final swing. The game checks for a crossing of the contact time so hit stop cannot apply damage twice. Each new X press needs a release. The ball spot, down and turnover are resolved by the football play, before the late-hit sequence.

The learned contact response affects live impacts. The post-whistle moves use authored joint poses and adjust to the other player's location. The punt targets the rendered helmet with a two-link leg solve. The timer decides whether the hit connects. The cleat and helmet can overlap at some angles. The zone selector uses contact direction, wrap type, player role and a fictional awareness score. These are game rules. They do not predict real injuries.

### Reproduce the checks

```bash
g++ -O2 -std=c++20 tools/clash-test.cpp -o /tmp/rushyard-clash
/tmp/rushyard-clash
g++ -O2 -std=c++20 tools/season-test.cpp -o /tmp/rushyard-season
/tmp/rushyard-season
/tmp/rushyard-season --tour
tools/full-contact.sh
```

The targeted tests cover shoulder timing, missed commitments, grip release, a failed challenge, the six-press sequence, cutaway skip, reserve availability and all twelve zone selections. The two randomized runs exercise 120 games apiece. The final command needs the packaged Linux game, FFmpeg and enough space for 247 screenshots. Check for `Clash input PASS` in the game log. That check requires a knockout, one combo, a changed starter and the next possession.
