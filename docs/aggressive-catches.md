# Archived aggressive catch film room

This describes the previous system. See [the current 24 catches](receiver-film.md) for the automatic gather, catch in stride and jump.

[Pick a catch and loop it](aggressive-catches.html) · [Watch all 30](screenshots/Pro/Catches/Aggressive30.mp4) · [Contact sheet](screenshots/Pro/Catches/Aggressive30.jpg)

The reel shows one live simulation per catch with a review camera. Playback is at half speed. Each frame is an original Unreal frame. The review camera stays out of normal practice.

## What to look for

The references are highlight descriptions and reporting. The game uses its own player, poses and motion controls. The examples below describe what informed each design, without claiming a frame match or a motion capture of the actual play.

| Reference | What to watch in practice |
| --- | --- |
| [Garrett Wilson reaching back against Houston](https://www.nfl.com/_amp/one-handed-wizardry-garrett-wilson-s-unbelievable-td-helps-jets-end-five-game-skid-with-win-over-texans) | 01 Sky hook, 05 Back shoulder and 06 Scissor reach. The hips and raised glove can go different ways. The free arm counters the reach. |
| [DeVonta Smith's one-handed touchdown](https://www.nfl.com/videos/can-t-miss-play-one-handed-td-catch-devonta-smith-submits-his-bid-for-snag-of-the-year) | 03 Outside toe drag, 13 Boundary lean and 23 Toe-tap steal. An outside reach and asymmetric leg positions sell the balance challenge. |
| [A.J. Brown turning through a one-handed grab](https://www.nfl.com/videos/can-t-miss-play-a-j-brown-makes-one-handed-td-catch-of-a-lifetime-vs-commanders) | 07 Turn and snatch, 12 Twist and cradle, 24 Inside reverse and 30 Spin-out. The receiver turns through the gather while protecting the ball. |
| [Jaxon Smith-Njigba tracking over his shoulder](https://www.nfl.com/videos/can-t-miss-play-jaxon-smith-njigba-s-stellar-over-the-shoulder-grab-yields-19-yard-gain) | 11 Over the shoulder and 14 Trailing glove. The receiver opens sideways instead of squaring up for a chest catch. |
| [Puka Nacua's wraparound catch](https://www.therams.com/video/rams-puka-nacua-snags-one-handed-wrap-around-catch-against-seahawks) | 02 Cross-body climb, 16 Windmill and 25 Backhand stab. Track the lead glove through contact, then look for the second hand joining the tuck. |
| [Courtland Sutton laying out](https://www.nfl.com/videos/can-t-miss-play-one-handed-td-catch-sutton-channels-his-vintage-self-vs-chargers) | 18 Sailing catch, 22 Full extension, 26 Diving hook and 28 Flying snag. Compare the one-glove and two-glove reaches and the fall onto the forearms. |

## How to trigger them

Use **Q** or **Xbox Y** while throwing or during flight. Tap for a lob, hold briefly for touch and hold through release for a bullet. Each group uses go, slant, out, dig, post, corner, curl and drag in that order, then a quick throw and a throw after the route has stopped. For example, throwing a lob on a corner route selects 06. The game mirrors the pose on the opposite side. Aim and time of release still affect the actual glove position and whether the catch succeeds.

These are 30 variations on the existing motion library. The route and pass type select a pose sequence. Arrival height, the ball path and the receiver's position determine the actual reach. The lead glove has to reach the ball on solo catches. This two-player drill has no defender, contact contest or two-foot sideline ruling. A boundary-style catch can appear in midfield. Four layouts end on the ground.

## Re-recording

From the project root with the updated game installed, run the following with an empty CatchReview scratch directory and about 10 GB free.

```sh
"./Play Throwing Practice.sh" -YardThrowsCheck -AllGrabs -UseFixedTimeStep -FPS=60 -RenderOffscreen -unattended -nosound -NoCrashDialog -stdout -FullStdOutLogOutput > /tmp/ry-grabs.log 2>&1
python3 tools/motion/aggressive-reel.py /tmp/ry-grabs.log
```

Raw frames go in `Builds/OneHit/Linux/Rushyard/Saved/CatchReview`. The encoder exports the numbered films, thumbnail sheet and frame index in `docs/screenshots/Pro/Catches`. Keep those three types of output together for the local film room.
