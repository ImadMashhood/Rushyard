# Defending a breakaway

In solo defense, turn the mouse to face the runner. Walk or sprint into him for an upright wrap. Left click only when you want to dive. Your movement follows the screen. If he gets by, the camera leaves the decision to turn upfield to you.

## Playing against the CPU runner

The runner reads your approach with a delay of 20 simulation steps, about a third of a second. You can sell one direction and cut back. He favors a juke against a square approach and a spin against an angle. A visible low dive can trigger a hurdle after ten steps if it is early enough. The defender stays tall and tracks the projected route against a jumping runner. He can also keep running if you are going to miss. Repeated approaches vary across attempts. His feet follow the same moves as the human runner, and a real hit can interrupt either move.

Adjust `ReactionTicks` in [RunnerRead.h](../../../Unreal/Rushyard/Source/Rushyard/RunnerRead.h) to tune difficulty. Increasing the delay gives the defender more time. It leaves running speed and tackle strength alone.

## What other football games do

| Reference | How the controls work | Decision for Rushyard |
| --- | --- | --- |
| [NFL Street, Xbox manual, defense controls](https://db.hfsplay.fr/files/2020/06/19/NFL_Street_-_Electronic_Arts_addIuU0.pdf#page=6) | The left stick steers. Dive and player switching use separate buttons. The manual describes a camera pullback and a risk of losing position on a missed power move. | Keep steering and diving independent. A defender picks a line and loses time getting up if the runner cuts away. |
| [Madden NFL 26 cameras](https://www.ea.com/games/madden-nfl/madden-nfl-26/accessibility) and [pursuit controls](https://www.ea.com/games/madden-nfl/madden-nfl-26/controls-hub/m26-xbox-defense-pursuit) | Camera tracking is automatic with selectable zoom. Xbox uses X for a dive, A for a breakdown tackle and right-stick flicks for high and low hits. | Keep movement and diving independent while aiming. |
| [College Football 26 cameras](https://www.ea.com/games/ea-sports-college-football/college-football-26/accessibility) and [tackle design](https://www.ea.com/games/ea-sports-college-football/college-football-26/news/college-football-26-campus-huddle-gameplay-deep-dive) | Automatic framing has three pre-play zoom options. The developers describe timing and aim as part of one-on-one tackles. | Once the defender plants, the runner can make him miss. Winning the approach still requires actual contact. |
| [Backbreaker defensive focus](https://www.ninersnation.com/2010/6/10/1509794/backbreaker-ps3-a-niners-nation) | A third-person defensive focus mode tracks the ball. The right stick is also used for football actions. | Keep the controlled player in frame and bias the focus slightly toward his opponent. |
| [ESPN NFL 2K5 first-person controls](https://www.gamesdatabase.org/Media/SYSTEM/Sony_Playstation_2/Manual/formated/ESPN_NFL_2K5_-_2004_-_Sega.pdf#page=17) | First-person mode gives the right stick horizontal look and provides a separate assignment locator on defense. | Offer horizontal and vertical manual aim with the mouse or right stick in solo play. Two-player mode keeps the shared view and second stick for player two. |

The manuals do not establish an exact camera turn when a defender gets beaten. The following values are specific to this drill.

## What to tune after playing

- The camera can orbit a full circle and pitch between 9 and 77 degrees. Crossing paths never reverses the view.
- At each step the defender predicts the first instant the current velocities will bring the two players within 1.05 yards. The arms prepare for a wrap only inside the last half second and before the goal line. If the runner cuts away, the reach drops. On straight body contact, the pads can briefly hold while the arms close. Sustained hand or forearm contact establishes a longer grip that can break under tension.
- The computer favors a standing wrap, with occasional committed attacks against a fast approach and a last-chance dive on a reachable line. A dive commits to a line at the plant. Seven-on-seven shares the intercept decision and has its own contact system.
- Recovery checks posture, planting, slip, tilt and grip. Thirty stable steps lead into a 21-step blend. The runner can queue an outward spin while regaining balance. During a get-up the controller works with a staged lift and clearance assistance.

## Film notes

In [Army Football B-Roll 2](https://www.dvidshub.net/video/629070/army-football-b-roll-2), frames 2119–2152 show shortened steps through a low reach. Frames 3492–3534 show a side wrap before the roll. Compare the dive at 4210–4252 with the late reach at 5463–5493 where the runner stumbles to a knee. These informed the separate reach, grip, dive and recovery decisions. The [running back drills](https://www.youtube.com/watch?v=Kf4UCoh5qvQ&t=1103s) show a loaded plant before the next stride. The frame numbers refer to the project's local copies. These are visual references. No new model was trained.

## Repeatable checks

Run from the project root.

| Command | What it exercises |
| --- | --- |
| `python3 tools/field/tackle/check_keys.py` | Held movement, Shift in either order, Space spins in both directions, free look, mouse dive and no automatic turn on a pass |
| `python3 tools/field/tackle/check_duel.py` | Standing grip, glancing hit, getting back up and returning to pursuit |
| `python3 tools/field/tackle/check_steering.py` | Short taps, braking, glancing hits, sideline limit, speed recovery and a queued spin |
| `python3 tools/field/agility/check.py` | Measured hip motion for jukes, dives in eight directions, a miss and a hit |
| `python3 tools/field/tackle/check_rig.py` in the field environment | Rotation axes and pile clearance in both orders |
| `g++ -std=c++20 tools/field/tackle/check_pursuit.cpp -o /tmp/check_pursuit && /tmp/check_pursuit` | Closing speeds, missed lines, dive decisions and score boundaries in both directions |
| `g++ -std=c++20 tools/field/tackle/check_runner.cpp -o /tmp/check_runner && /tmp/check_runner` | Delayed response, misdirection, side choice, commitment and open lanes |
| `python3 tools/field/tackle/check_runner_duel.py` | Seven packaged one-on-one approaches, including human dives that can interrupt runner moves |
| `python3 tools/field/tackle/check_hurdle.py` | Jump clearance, early and late takeoff, physics handback and selective Hit Stick triggers |

## Tackles and aiming

[EA’s Madden NFL 27 guide](https://help.ea.com/en/articles/madden-nfl/how-to-tackle/) calls for a tackle input near the carrier. The right stick chooses hit, cut, lunge or wrap. Xbox X commits a dive and A chooses a conservative tackle. EA does not define a guaranteed outcome for steering two players together without pressing a button. The [NBA Street Vol. 2 guide](https://gamefaqs.gamespot.com/ps2/583517-nba-street-vol-2/faqs/23251) pairs positioning with timed steals and blocks. That is useful for thinking about commitment, but basketball has no equivalent to a football dive.

A camera experiment for later would keep the runner’s view aligned downfield. A trailing defender could turn only after the carrier has clearly passed him and stayed ahead for a short interval. Preserve movement through that turn and let the mouse override it. Use movement to suggest the dive line, show a short landing indicator and lock the direction at the plant. This build retains the existing free-look controls.
