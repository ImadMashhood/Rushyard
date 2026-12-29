# AFD South • Arcade football research

**Design recommendation** — Build the game around one decision that can change after the snap. If a defender cuts off a direct pass, the quarterback can bank the ball off the boards. Give the defender a chance to read the bounce and give both players a reason to care about the style meter. Keep the person holding the controller in charge when the boost starts.

This report separates published mechanics from proposals for the four AFD South teams. It draws on manuals, a developer interview, contemporary reviews and the Reborn team's own notes. I reviewed published material without running the original games or accessing EA’s internal source. The proposed values and mechanics below are candidates for playtesting.

## What Reborn actually changes

[NFL Street Reborn](https://nflstreetreborn.com/) is an unofficial community mod built around the US GameCube release of *NFL Street 2*. Its [FAQ](https://www.nflstreetreborn.com/faq) and [Windows guide](https://www.nflstreetreborn.com/blog/install-on-windows) specify that the player supplies the underlying game. An [early announcement and subsequent correction](https://www.reddit.com/r/NFLStreet/comments/159u73n/announcing_nfl_street_reborn/) explain why some descriptions point to the first title. The project switched to the sequel for more customization.

| Area | What the Reborn team documents | What that means for AFD South |
|---|---|---|
| Roster | The [FAQ](https://www.nflstreetreborn.com/faq) describes hand-set ratings. The [midseason update](https://www.nflstreetreborn.com/blog/midseason-roster-update) adjusts specific abilities such as passing, tackling, coverage and speed individually. | Keep existing aliases and positions. Assign football attributes separately from each player's rank in the top 10. A highly ranked guard should excel at blocking without outrunning a receiver. |
| Visual identity | The same [update](https://www.nflstreetreborn.com/blog/midseason-roster-update) reports jersey sides getting reversed, incorrect nameplates and missing numbers. | Give every player a stable ID. Bind kit, name and number to that ID. Test both home and away choices in the actual camera view. |
| Competitive play | The [online page](https://nflstreetreborn.com/online) describes ranked and casual series with live stats. The [lead developer's report](https://www.nflstreetreborn.com/blog/bans-blog-1) describes experimenting with team bans because players repeatedly chose the same teams. | Track win rate by matchup and first possession before adding bans. With four teams, removing two would leave only one possible pairing. |
| Power moves | The [midseason notes](https://www.nflstreetreborn.com/blog/midseason-roster-update) mention a CPU problem when only the first boost tier was enabled. | Treat boost activation as a decision available to humans and AI under identical conditions. Test that each can hold and spend it. |

The [project terms](https://www.nflstreetreborn.com/terms) discuss free sharing, videos and restrictions on selling the mod. They do not grant permission to extract and reuse the underlying football engine, character models, music or uniforms. A separate license on a launcher covers that software within its stated scope. No game art, game logic or numerical ratings were imported for this report.

## How the series evolved

EA's Tom Goedde explained in a [2004 developer interview](https://ogxbox.co.uk/media/com_eshop/attachments/Nfl_Street_2_Strategy_Guide_2004_Book.pdf#page=4) that the studio wanted a form of football that was easier to pick up than a full simulation. The important design tension is how much the player still controls once an extravagant move starts.

| Game | Player decisions | What can go wrong |
|---|---|---|
| *NFL Street* | A two-way seven-player lineup makes every choice a tradeoff. Style builds a powerful pre-snap ability. A rival can spend their own charge to cancel it. See the [Xbox manual](https://db.hfsplay.fr/files/2020/06/19/NFL_Street_-_Electronic_Arts_addIuU0.pdf#page=14) and [game overview](https://www.mobygames.com/game/12193/nfl-street/). | A [retrospective reviewer](https://gamingpastime.com/nfl-street-xbox-review/) found saving the charge to cancel the opponent more attractive than initiating it. A symmetric cancellation rule can make both sides afraid to spend. |
| *NFL Street 2* | The [GameCube manual](https://www.gamesdatabase.org/Media/SYSTEM/Nintendo_GameCube/Manual/formated/NFL_Street_2_-_Electronic_Arts.pdf#page=6) describes a lower tier consumed by actions and a more automated second tier. A player can spend early or wait. Wall interactions award extra style in particular places. | The automatic sequence can take the most exciting play away from the player, a criticism also noted by [Retro Handhelds](https://retrohandhelds.gg/nfl-street-reborn-taking-it-to-the-streets/). |
| *NFL Street 3* | The [PS2 manual](https://www.videogamemanual.com/PS2/NFL%20Street%203%20%28USA%29.pdf#page=9) describes banking up to three charges, spending on specific moves and timing counters. Aerial actions depend on jump timing. | A [contemporary review](https://www.gamesradar.com/nfl-street-3-review/) flagged imprecise special controls. A strong effect needs an unmistakable input and an obvious response. |

**Which details belong to which game?** The first-to-seven-touchdowns target and the suggested three-play boost are choices for this project. The manuals describe other scoring and boost options. [EA's release announcement](https://nintendoworldreport.com/pr/10199/nfl-street-2-available-december-26th) describes a quarterback using a wall for elevation and a new passing lane. The sources reviewed do not establish a general-purpose physics simulation for ball ricochets. A deliberate bank pass is a useful interpretation of the requested backyard rule. The late-hit confrontations and steroid decisions in the earlier pitch resemble [*Blitz: The League*](https://www.operationsports.com/what-2k-can-learn-from-blitz-the-league/). Those can be evaluated separately after the football controls work.

## The decisions inside a play

The [Street 2 manual](https://www.gamesdatabase.org/Media/SYSTEM/Nintendo_GameCube/Manual/formated/NFL_Street_2_-_Electronic_Arts.pdf#page=5) describes a quick match with seven selected athletes, optional automatic selection, lineup assignments on both sides, play selection and last-second changes. A [GameCube review](https://www.gamingtarget.com/article.php?artid=4110) explains why this matters. The seven have to defend after they give up the ball, and an improvised pitch or evasive move can turn a failed play into a score. The following proposals apply that insight to the [existing AFD South rosters](../top-10.md#afd-south).

### 1. Select seven from ten

Use one quarterback, two blockers, two wide targets, a running back and a flex player. These seven roles complete the six positions in the initial pitch. Let the flex player screen, run a short outlet or provide an extra block. Give the same seven defensive jobs and show the player what changes before confirming a substitution.

| Team | Suggested first play | Distinct weakness to test |
|---|---|---|
| Houston | CJ Round looks for Nico Cummins on the sideline, with Dalton Sucks available underneath. A cornerback can carry out of the backfield. | No listed running back and only one listed offensive lineman. Show how defenders fill the gaps. |
| Indianapolis | Jonathan Swift follows Bernhard Rainmann and Tanor Tortolini, with Alex Piece drawing a deep defender. | Committing two blockers can leave a difficult matchup on defense. Test the long tight-end alias on jerseys and HUDs. |
| Jacksonville | George Washington and Suckobi Meyers cross, with Butthole Tootin as the outlet. | No listed offensive lineman. Let Josh Allen III and Fuksade Oldloon protect the pass. |
| Tennessee | Tony Polehard threatens a run behind Peter Scrotumski and JC Christian. Quandale Dingle cuts inside behind the linebackers. | A heavy front leaves fewer coverage specialists. Test the defense against a spread formation. |

### 2. Give the offense and defense a readable choice

Three calls are enough to test the first match. An inside run tests blocking. Crossing routes test a switch in coverage. A wide release and an underneath outlet test whether the defense will leave the middle to guard a bank pass. Pair these with three defensive responses, pressure, shallow coverage and a deep safety. Show actual routes before the snap and keep receiver identifiers stable through the crossing point.

The defender should see the same throw release and wall contact as the quarterback. Track the nearest useful intercept point instead of chasing the ball's current location. If two defenders close the same route, retain one defender between the runner and the goal. A quarterback who keeps the ball repeatedly should encounter outside containment on a subsequent call.

### 3. Make the wall a football decision

For a flat vertical board, reflect the receiver's predicted catch point across that board. The line from the release point to the reflected target identifies a possible contact point. Reject attempts beyond the playable board, above the rim or behind an end line. Recalculate the lead for the longer trip. This geometry assumes a perfect horizontal reflection. If a bounce loses speed, update the second leg's travel time and receiver lead accordingly.

Only reward a bank when there is a release, one legal wall contact and a controlled reception on the same pass. A shot into the regular boundary should have a clear failure outcome. An interception should cancel the passing bonus. Compare a direct throw and a bank toward the same receiver. The bank should clear a defender in one situation and give a recovering defender time to arrive in another.

### 4. Reward style and keep the boost playable

A starting playtest budget could award 30 of 100 points for a completed bank pass, 15 for beating an engaged defender with a juke, 20 for a sack and 30 for an interception. Award each event once, only after the action resolves. Keep score and style separate. The game ends at seven touchdowns, even if the losing side has more style.

Let a full meter persist until the player triggers it. A three-snap trial is easy to communicate with three visible marks. Activation mid-play consumes the current snap at the whistle. A menu, pause or replay consumes nothing. On offense, absorb the first glancing tackle and accelerate more quickly. On defense, shed an initial block and close space faster. Keep interceptions, clean tackles and bad pass choices meaningful. Prevent a powered play from refilling its own charge. Log how often users spend immediately, hold to defend or finish with an unused meter.

### 5. Make contact legible from the gameplay camera

Use the collision angle and relative approach speed to distinguish a glancing hit from a square tackle. Resolve the ball spot once on contact, then let the bodies follow through. Otherwise the length of a fall animation can decide a fourth down. Keep hands close to the ball during handoffs, plant the outside foot on a hard cut and show a recovery step after a missed dive.

For the Blender and Unreal art pass, check the team color, shoulder silhouette and number at the smallest on-field player size before spending triangles on face detail. Reserve the brightest contrast for the carrier, ball and playable boards. Place the busiest stadium elements above eye level. Check the view from both end zones because the same floodlights can illuminate the front of one team and obscure the other.

## Playtest checklist

These are proposed acceptance tests. They have no recorded results in this report.

- Play the six unique team pairings twice, swapping who attacks first. Confirm seven per side, unique identities, correct kit colors and readable receiver labels.
- Put one defender in a direct throwing lane. Confirm a timed bank can bypass them, then move the defender to the rebound and verify they can break it up.
- Tackle on each side of the line to gain, at the goal line and against a board. Check for duplicate style rewards, two whistles, tunneling and spots that drift with animations.
- Fill a meter, hold it through a turnover and activate it late. Confirm that pausing, repeated button presses and replaying the result cannot add or remove a charge.
- Run a game to 6–6 with both teams charged. Verify control remains live through the deciding throw and score, the match ends once and a rematch clears both meters.
- Compare time to first snap, median play length, pass completion rate by route, missed-tackle recovery time and scores per possession. If one call wins every test, tune the defensive read before increasing everyone’s speed.
