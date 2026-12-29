# Rushyard • AFD South field guide

Launch **Play Rushyard.sh**. Pick a home club with A/D and an opponent with the up/down arrows. **L** opens both lineups. **U** opens Pickup. **T** opens South Tour. **Enter** starts a normal match. It is one local player against the computer. First to seven touchdowns wins.

[Match highlights](screenshots/Pro/South-Match.mp4) · [All 40 scouting cards](afd-south-ratings.md) · [Lineup screen](screenshots/Pro/Skills.png) · [Pickup screen](screenshots/Pro/Pickup.png)

## A first series

1. On offense, open the playbook with Tab or LB and choose a route. Close it and press T or gamepad B to change the slot to an outside release. Space or A snaps. H or Y starts a running play.
2. Throw with 1–4 or X/B/A/Y. Holding Q or LT sends the pass off the boards. A nearby defender can challenge a catch. Watch the blue X and tap repeatedly only when the two bars appear.
3. After the catch, sprint with Shift or RT. Pitch to a teammate behind you with L or gamepad X. The closest eligible upright, unengaged teammate within ten yards gets the ball. A pitch awards style once per play. Its short flight is visual and possession transfers immediately.
4. On defense, E or LB switches defenders. **C or right stick click** bumps a receiver within 1.76 yards. A miss costs speed and energy. Get into position before the throw or disrupt the catch as the ball arrives. Rushyard has arcade contact rules and no penalty flags.
5. On a throw the defender nearest the projected landing point becomes yours. **Y** swats with a longer reach. **X** tries to intercept. Release the stick for pursuit assistance or steer manually. You can change your choice in flight. An uncontested pick can go straight to a return. A close catch starts a duel. Missing a pick slows your defender. A breakup on fourth down gives the defense the ball at the previous spot.
6. A pick or a successful strip reverses roles immediately. Steer the returner upfield. A return stopped in the field gives the new offense first down. A catch in the defender’s own end zone gives a touchback. The game tracks passing, net yards including returns, defensive picks, swats, takeaways and duel wins for both sides.

## Events and buttons

| Event | Trigger | Input and consequence |
|---|---|---|
| Catch or pick | Both players can reach the same pass and the defender plays the ball | Tap X. Winner runs with it. Catching and passing face coverage and hands. |
| Break the wrap or finish | One upright tackler establishes a sustained grip with enough closing speed | Tap X. Security and leverage face tackling and leverage. A successful escape leaves the play live and another defender can finish it. |
| Secure or strip | High contact load or an exposed ball during a qualifying grip | Tap X. Hands, security and tackling affect this race. A strip changes possession. This is a contested ball in the tackle, with no separate free ball bouncing on the turf. |
| Showboat | Running in space | T or D-pad down raises the free arm, earns style and slows the player briefly. Ball exposure lasts through the play. |
| Hit stick or truck | Approach with a clear lane | R or D-pad right commits a shoulder. Timing and closing angle matter. A missed commitment opens a lane. |
| Post-whistle hit and follow-up | Eligible tackle and a short opportunity after the whistle | F or RB starts the existing encounter. Follow the prompts. Six fresh X presses charge the punt. This remains a separate timed event. |
| Sideline recovery | Injured player with a remaining use | J or D-pad left starts and locks the existing timing game. Aim with the stick. |
| Meter decision | Fill style | B or D-pad up spends it. G or LT plus D-pad up stores it. Fill again to double. Opposing active charges cancel each other. |

**How the race works.** The match holds at the contested pose while the camera moves. Both bars start empty. Each fresh press contributes 7.8 plus 0.094 times the displayed rating in percentage points. Rating 60 gives 13.44% per tap, eight taps from empty. Rating 95 gives 16.73%, six taps. Form, leverage, position and active boosts can change the matchup rating. Holding X earns one tap. A short input guard filters repeat events. The CPU starts after 0.29 seconds and its rhythm varies. First to full wins. At 1.78 seconds, the higher bar wins. The offense retains ties on the same simulation tick. The race clock runs independently of hit slow motion.

## What the reference material supports

The original game's [Xbox control chart](https://db.hfsplay.fr/files/2020/06/19/NFL_Street_-_Electronic_Arts_addIuU0.pdf#page=6) describes context-sensitive inputs for passes, pitches, catches, deflections and audibles. The [meter section](https://db.hfsplay.fr/files/2020/06/19/NFL_Street_-_Electronic_Arts_addIuU0.pdf#page=14) describes style earnings and spending a charge to cancel another. The [2004 strategy guide](https://www.ogxbox.co.uk/media/com_eshop/attachments/Nfl_Street_Strategy_Guide_2004_Book.pdf#page=8) covers two-way team construction and pickup play. A [review](https://videogamecritic.com/mobile/ps2nn.htm?e=61408) describes the risk of styling while carrying the ball.

The closest documented rapid-press example I found was shaking off opponents in the sequel’s [carrier mini-game](https://ogxbox.co.uk/media/com_eshop/attachments/Nfl_Street_2_Strategy_Guide_2004_Book.pdf#page=18). I could not verify a two-bar mash-X race in the first game. Rushyard’s three races, scoring formula, presentation, medical timing and follow-up prompts are original design choices. Wall movement draws on the later games. [Earlier research](gameplay-research.md) separates the sequels and the Reborn mod.

| Area | Rushyard coverage | Remaining differences |
|---|---|---|
| Quick game | Four clubs, editable two-way sevens, reserves, first downs, four downs, turnovers, seven-TD target | Fixed scoring and field. No configurable point target or conversion plays. |
| Pickup | Shared pool of 40, position-aware CPU, selectable starter order, redraft with G or LB | Home picks first in each round. Each club gets a QB, six other starters and three reserves. |
| Offense | Four play families, slot audible, bank pass, pressured release, run, pitch, spin, juke, hurdle, stiff arm and wall vault | No custom play editor, dedicated wall-catch command or separate trick-play catalogue. |
| Defense | Three calls, switch, jam, pursuit, swat, pick, return, dive, assisted tackle and strip | No penalty simulation or full loose-ball scramble. |
| Style | Chains, risk/reward flex, stored and double charges, three-play boost and counter | Duration and scoring are specific to Rushyard. |
| Progression | Three-stop South Tour, objectives, recruits, unlockable kits and local saves | No long-form create-a-team campaign, online leagues, local multiplayer or standalone party-game suite. |
| Contact | Live tracker for the principal pair when installed, reactive fallback, injuries, substitutes and post-play actions | Other players use game simulation. No full 14-body neural simulation. Injury labels are gameplay effects. |

## Reproduction

Run `./"Play Rushyard.sh" -YardFullGame -UseFixedTimeStep -FPS=30` for the input-driven Houston–Indianapolis demonstration. It exits after the result screen. This is an automated player facing the ordinary CPU. It sends input through the same match simulation and never assigns a touchdown or a winner. The highlights are selected sections of this run, captured offscreen at a fixed step without audio.

Run `g++ -std=c++20 -O2 tools/full-game-test.cpp -o /tmp/rushyard-match && /tmp/rushyard-match` from the project root for the matchup sweep and rule checks. The automatic pilot varies the snap, routes, reaction delay and button rhythm. Results characterize that pilot only.

The local launcher starts the installed SOMA tracker on a private socket. Set `RUSH_CONTACT=cpu` for CPU inference or `RUSH_CONTACT=off` to use the built-in response. The gameplay simulation decides the spot and possession. The tracker drives the two main bodies from their entry poses. At the whistle, target tracking stops and ordinary contacts ease down to 5.5% residual motor gain with passive joint damping. Severe impacts can cut the runner's motor force completely after a brief reflex. The ball follows the simulated forearm during that transition. The packaged executable alone falls back to built-in motion without the local worker and model.

### Checks for this build

The final simulation sweep completed 120 matches across 12 ordered club matchups and ten pilot variations. In 4,853 snaps there were 1,419 catch races, 529 wrap races and 281 strip races. The defenses recorded 426 interceptions and 465 swats. The pilot completed 48 laterals and won 88 games. Its use of automatic targeting, quick reads and repeatable taps gives it an advantage. Human difficulty still needs playtesting.

Separate scripted checks verified a fourth-down breakup at the prior spot, the new series after a return, a successful strip, receiver contact, valid and invalid pitches, cancellation of opposing boosts, steady button holds, and unique draft picks. In the packaged Unreal game, the automated Houston–Indianapolis match finished 7–6 in 50 snaps. The input tests also went through team selection, a complete pickup draft, a slot audible, the tour, and a post-play sequence. The contact test exercised the actual tracker on both the CPU and CUDA. The executable dependency audit covered 12 Linux binaries. This is a local test and does not establish frame rate or compatibility on other GPUs.
