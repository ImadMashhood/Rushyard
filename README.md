# Rushyard · AFD

**[Download the Windows 11 x64 WSL preview](https://github.com/ImadMashhood/Rushyard/releases/tag/windows-wsl-preview-1)**. Choose **Rushyard-Windows-WSL.exe** under Assets and double-click it. The launcher contains the compiled game. You do not need Unreal Engine, Rust or a compiler.

The first launch asks before installing WSL 2 and a dedicated Fedora runtime named `Rushyard-Game-44`. Allow several GB of storage and an internet connection. If Windows needs a restart, reopen the file afterward. Keep the console open while playing. This unsigned preview uses WSLg and needs hardware virtualization. Windows startup, GPU acceleration and gamepad support are unverified. The software rendering fallback can be extremely slow. Use keyboard and mouse if your controller is unavailable.

To rebuild this preview on Linux, package the game first, install Go 1.22 or newer, then run `bash tools/windows/package.sh`. The executable and checksum go in `Builds/WindowsWSL`. The [native Windows build instructions](#windows-x64) below are a separate route for developers.

Launch **Play Rushyard.sh** for the main 7v7 game. **Play 8v8 Practice.sh** starts the narrow field with a fullback and a second deep safety. Both launchers use the same Unreal game, player controls, scoring and contact system.

## Roster Studio

Run **Open Roster Studio.sh** to start the local service and open [Roster Studio](http://127.0.0.1:8765/). Use **Connect** on the host computer to pair a phone on the same trusted Wi-Fi network. Anyone with the private link on that network can edit the roster. Stop the service with `systemctl --user stop rushyard-studio`. Run the launcher again after rebooting or changing networks.

Select a player to rename them or leave an image suggestion. **Save & next** steps through the filtered roster. **Changes** lets you review and export edits. The service saves them in `outputs/Roster edits.json`. It also writes name and jersey overrides into `Content/League/Names.tsv` for the game. Return to the main menu for saved names to take effect. Image suggestions stay attached to the player for later artwork revisions.

The [club gallery](outputs/Rushyard%20Logos/All%2016%20clubs.png) shows the 16 logos. Run `node tools/pack-clubs.cjs` from the project root to rebuild the transparent PNGs and game sheets from `art/identity/club-sheets`.

## Playing Rushyard

### Training

[Training menu](docs/screenshots/Game/Training.png) · [Running back drill](docs/screenshots/Game/RunDrill.png)

Pick **Training** on the home screen. Select your club and opponent with left or right. Highlight **Running Back** and use left or right to switch between offense and defense. **A / Enter** starts the selected drill. Each set lasts ten attempts, with automatic resets between reps. After the last attempt, press **A / Enter** to retry or **B / Backspace** to return to Training.

| Drill | Goal | Points |
| --- | --- | --- |
| Running back · offense | After the countdown and whistle, beat five zone defenders from 30 yards out. | 100 for a dodge, 150 for a broken tackle, 300 for a touchdown. One evasion award per defender per attempt. |
| Running back · defense | Stop a CPU back one-on-one before the goal line. | 200 per takedown. |
| Passing | Choose among 32 pass plays and throw behind the guards. | 100 for a completion, or 250 if a defender is within 1.8 metres of the receiver. |

### Equipment and contact

The 7v7 and 8v8 lineups use independently sprung shoulder caps. The rounded pad shapes in the live contact worker can lift the struck shoulder without a chest hit. Slow motion follows the same contact, including the pad tipping and settling on its straps. [Watch the isolated collision and helmet tests](outputs/Rushyard%20Equipment.mp4).

Hard helmet contacts accumulate wear for each player during a game. The faceguard, visor and shell can release separately. Loose gear tumbles and bounces on the field without affecting possession. At the next snap the player gets replacement parts. Wear carries across snaps until the helmet comes off or a new match starts. Use `-ClassicKit` for the older mesh.

[Compare the impact spray and watch the turf absorb the drops](outputs/Impact%20Comparison.mp4). The comparison uses identical controlled hits. The close-up accelerates drying once the drips stop. To rebuild just the spray and turf materials, run `FOUNDRY_IMPACT_ONLY=1 tools/arena/import.sh` before packaging. Add `-HitReview -SoakCheck` to a `-YardKitCheck -GearCheck` run for the absorption test.

Run `tools/impact-review.sh` with the Linux game installed and the field environment configured to test and record the equipment. The first clip replays a shoulder-only collision in the physics solver. The second tests recoil and release thresholds with controlled loads on a fixed stance. Regenerate the mesh assets with `PLAYER_PYTHON=/path/to/blender-python tools/build-impact-kit.sh` using Blender 4.3's bpy and NumPy, then package the game. The original South rigs are kept separately.

[Compare fresh and worn turf, see the new stands and inspect the players](docs/field-review.html) · [Browse the four original South uniforms](docs/south-uniforms.html)

![Rushyard play calls](docs/screenshots/Game/Playbook.png)

| Field | Offensive start | Defensive start |
| --- | --- | --- |
| 7v7 · 53⅓ yards wide | `./"Play Rushyard.sh"` | `./"Play Rushyard.sh" -YardDefense` |
| 8v8 · 40 yards wide | `./"Play 8v8 Practice.sh"` | `./"Play 8v8 Practice.sh" -YardDefense` |

The previous full game, throwing and safety launchers are shortcuts to the same game. Both fields measure 100 yards between goal lines. The default launch puts you on the receiving team. The defensive launch puts you on the kicking team. Four downs earn 10 yards. Picks, fumbles and kick returns stay live. Turnovers start the next series at the actual spot, measured from the new offense's goal line.

[Full keyboard and Xbox controls](docs/control-map.md) · [Kickoff](docs/screenshots/Game/Kickoff.png) · [Field goal](docs/screenshots/Game/FieldGoal.png) · [Final stats](docs/screenshots/Game/Final.png)

### Optional Gen 5 running trial on Linux

Run `./"Play Proto Run.sh"` for the full game with live Gen 5 forward running. Use `./"Play Full Game.sh"` to return to standard running. The optional launcher uses the local field environment and a CPU export of the frozen round 331 checkpoint with a 5.20 m/s target cap. Run `RUSH_RUN_ROUND=100 ./"Play Proto Run.sh"` for the previous 5.60 m/s experiment. First export requires the training environment and the original weights. No training starts. Each active player has a separate MuJoCo runner. Steering and field speed stay under game control. At higher speeds the runner simulation advances faster. Round 331 resets to a matching stride only if the runner loses balance. Side steps, special moves, catches and contact still use their usual controllers.

A return remains live across the receiving goal line. Use **F / Y** to down a kick fielded in your own end zone before leaving it. A return downed in the field starts first down at its earned spot. Retreating into your own end zone and getting tackled there awards a safety and a free kick from the 20.

## Illustrated rosters

Each club has a transparent sheet of ten illustrated characters in `Content/League/Caricatures`. Draft, lineup and whistle cards all follow each player's original roster ID. After replacing a sheet or changing the roster, run `python3 tools/league-portraits.py` with ImageMagick installed to verify the player order and rebuild the portrait coordinates before compiling.

## On the field

Only the player you control has a lime name tag. **Settings → Player Names** toggles the tag. After a run or catch the recap shows the ball carrier’s caricature, full name and net yards from scrimmage. A sack credits the defender. Punt and interception returns measure yards from possession. Kickoff returns skip this card. Advance to the next play to dismiss the recap.

## Start a game

Menu music plays through setup and fades when you enter a game or drill. Press **F6** or click the **right stick** to skip. The playlist loops through GHOST, POP YA CHEST, Godspeed and THIEVEN. Settings → Master Volume controls music and game sound together.

### Play a friend online

1. Both players launch the same build and field size. Choose **Multiplayer**.
2. Choose **Host Game**, then press **C** or **A** to copy the private single-use invitation. Send it to your friend. Stay on the invite screen until they connect. An unused code expires after 15 minutes.
3. Your friend chooses **Join Game**, pastes with **Ctrl+V** or **Y**, then presses **Enter** or **A**.
4. Use left and right to choose a club. Each player presses **Enter** or **A** to lock in. The home team receives. The away team starts the kick. During play selection, use up and down for plays and left and right for pages. Your opponent sees only whether you locked in.

The host runs the match. The included rushyard-link helper connects over the internet using Iroh, with a relay when direct connectivity is unavailable. No port forwarding is needed. Keep the invitation private. Leaving ends the match for both players.

### Local kickoff and draft

[Kickoff team selection](docs/screenshots/Game/KickoffClubs.png)

Use up and down to focus either club, the opening kick or the lineup button. Left and right cycle teams or change the opening kick. Press **X / R** for a random team while a club is selected. The ratings preview uses the default starters, before the draft or any substitutions.

The matchup helmets are club-colored renders of [Football helmet by Poly by Google](https://poly.pizza/m/8Htf9hrbXkE), used under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). Run `node tools/kickoff-helmets.cjs` to regenerate them from the local GLB. Set `CHROME` if Chrome is installed outside `/usr/bin/google-chrome`.

Both launchers open the main menu with 16 clubs across the South, East, North and West. Choose **Kickoff** for the selected club's ten players or **Draft** to choose from all 160 players. Select your club, your opponent and who gets the first offensive drive. Your team wears its home colors and the CPU wears its away kit. Both sides can choose the same club. The position next to each jersey number is the player’s original position. Each team fields two guards on offense and a single nose tackle on defense. Other defenders can blitz.

- In Draft, left and right cycle through all clubs. The four visible tabs change as you cross division boundaries. Click the arrows beside the division to jump between divisions. Move up or down and press **A / Enter** to pick. The CPU immediately takes a random remaining player. Each round removes both picks. Press **X / Backspace** to undo the last round. Ten picks each give both clubs a full roster.
- Review **Offense**, then **Defense**. Highlight a position and press **A / Enter** to choose any starter or reserve. Assigning another starter swaps their positions. Left and right also cycle players directly. A player may start on both units.
- Choose **Start Game** on the defense screen to commit the selections. **Pause → New Game** leaves the current score intact until confirmation. The two lineup screens return before every new game.

## Film room and personnel

Launch **Open Film Room.sh** and visit [the local viewer](http://127.0.0.1:8764/). Drag to orbit, scroll to zoom and press Space to pause. Left and right step by one frame. **Source** shows tracked observations beside the game. **Compare** opens the matching pre-rebuild take when available or another clip by percentage. **Grip** follows the ball up close. **Copy frame link** preserves the clip IDs and current frame. [Recording notes and controls](docs/film-room.md) describe the coverage and how to refresh it.

The active selection includes 24 [catches](docs/receiver-film.md) across eight directions, nine running flourishes, 11 positive and 11 negative post-play reactions and ten touchdown celebrations. **Source** shows which clips share a recording and how it was adapted.

Try the [stadium run](docs/film-room/OpenField.mp4), [new and previous sprint](http://127.0.0.1:8764/#RY002/140/previous), [tracked carry](http://127.0.0.1:8764/#RY148/124/source) and [jump catch](http://127.0.0.1:8764/#WR003/37/source).

During offensive play selection press **H / right stick up** or click **Personnel**. Toggle backfield or flex alignment while keeping your chosen starters. On eligible passes Flex RB moves target **4 / RB** wide. Handoffs keep a dedicated runner. After the snap **H / A** hands off when a back is available.

## Match rules

- Play four three-minute quarters. The clock runs during scrimmage plays and punts or field goals, and on live kick returns. The playbook and conversion tries are untimed. An in-bounds play that keeps possession costs ten extra seconds between snaps. Use **T / LS** during the dead ball to cancel the runoff. If fewer than ten seconds remain, call timeout before leaving the whistle sequence. Each team gets three per half. The opening receiver kicks off after halftime.
- A touchdown scores six. Press **Enter / A** to kick for one or **2 / Y** to run a play from the two for two points. A field goal scores three. A scoring team kicks from its 35 after the try or field goal unless the half, game or overtime rules take over.
- A tied fourth quarter starts overtime. Each team gets a possession from the opponent's 25 and one timeout per overtime period. The game compares scores after both possessions. A tie starts another pair with the order reversed. Press **Enter / A** at the final player stat sheet to choose a new matchup and lineups.
- The game uses arcade special teams rules. A direct kickoff touchback starts on the 35. A kickoff that first touches the landing zone and then goes into the end zone starts on the 20 if downed there. A punt touchback starts on the 20. A kickoff out the side gives the better of the 40 or the exit spot. A clean missed field goal gives the better of the kick spot or the 20. A blocked extra point ends the try. The existing player in the QB slot handles kicks.

## Special teams

**Fake field goals and fake PATs** are available in the aiming phase before starting the meter. Press **1 / X** to take the snap as the holder and pass, or **2 / Y** to run. For the pass, use the regular receiver buttons after the holder gets the ball. Getting into the end zone on a fake PAT scores two points.

On offense, click the kick option above the play cards or choose **P / LT** for punt or **K / right stick click** for field goal in the playbook. **N / B** cancels before you start the meter. Aim with the mouse, A/D or left stick. Press **Space / Xbox A** once to start, again to set power, then hit the middle of the accuracy bar. The white mark suggests power. The dotted line previews your direction. During coverage, use Tab / B to switch.

On the receiving side, the returner tracks a kick until you steer. Call a fair catch with **F / Y** before the ball lands. You can run out a kickoff caught in your own end zone or take a touchback with **F / Y** before leaving it. A live return uses the usual dive, spin, juke and hurdle controls. The kicking side gets the nearest available coverage player facing the returner. A muff or block keeps the ball in play until recovery or a dead ball.

[Field play references](docs/field-play-references.md) · [Deferred animation requests](docs/next-animation-pass.md)

## Calling a play

Both teams huddle while you choose. Each folder has two pages of four cards. The 56 offensive calls cover Quick, Deep, Intermediate, Screen / PA, Tricks, Situational and Run. The 16 defensive calls are split between Coverage and Pressure. Read the lime route first, then look at the alternate routes and the back. The lower strip shows drive and player stats.

| In the playbook | Keyboard and mouse | Xbox |
| --- | --- | --- |
| Change folder | Q / E or click a tab | LB / RB |
| Change page | Up / Down or click the page | D-pad up / down |
| Previous folder | Backspace | B |
| Highlight a card | Left / Right or hover | D-pad left / right |
| Call a play | 1–4, click a card, Space or Enter | A |
| Flip a play | F | Y |
| Save favorite for this side | G | X |
| Call favorite, including flip | R | RT |
| Change sides | V | View |
| Skip the run to the line | Space or Enter | A |
| Reopen the book at the line | N | X |

**Wait until the team sets, then press Space or A again to snap.** Ground plays automatically run the exchange or put the QB in control on a keeper. On defense, switch defenders and move before the snap. The CPU calls plays from all seven folders and snaps on its own after a variable delay. The line of scrimmage stops an early crossing. A covered CPU quarterback can check down or scramble. After the whistle, watch players recover and react or press Space or A to return to the next call.

On a halfback pass or slot pass, wait for the exchange and use the normal pass keys. On a flea flicker, wait for the ball to come back to the QB. A hook and lateral needs the first wideout to secure the pass upright with the slot close behind. Two-point look is a formation you can also select during a regular down.

[Defensive calls](docs/screenshots/Game/Pressure.png) · [At the line](docs/screenshots/Game/Field.png)

**On defense**, move the mouse or right stick to look around before the snap, during coverage, while defending kicks and when fielding a kickoff or punt. Movement follows the camera. During open play, steer your defender or interception returner with the left stick. Releasing it preserves their last heading. The default view faces downfield from behind the offense and frames your defender along with the ball. Route lines and offensive play details are hidden. Classic keeps the old reverse view and pursuit pan. Interceptions keep their return orbit.

A gold and white ring marks the predicted first ground contact for passes and returnable kicks. The marker disappears on tips, loose balls and fumbles. The ball may be caught before reaching the ring. [See a kickoff return](docs/screenshots/Game/KickLanding.png).

**Running and scoring.** Press **L / B** in open space for a flourish. Cuts and contact interrupt it. Hurdle landings can kick up dirt onto the jersey. Touchdown celebrations depend on who reaches the scorer. Press **Space / A** to skip. [See the movements and timing](docs/phase-6-movement.md).

**Rushing the passer.** Choose Pressure, move your defender up to the line and attack an open lane on the snap. Run into the QB to wrap or use the Hit Stick with left click / X. You can interrupt the windup until the ball leaves the hand. Bring the passer down behind the line on a passing play to record a sack. The scoreboard shows SACK, and the defender earns a stop and a sack (SK). A designed keeper is a run.

## Pause and settings

Press **Escape** or the controller **Menu** button to pause. Choose **New game** to change either team and pick offense or defense for the opening drive. Confirming the new game clears the score. Navigate with the mouse, arrow keys and Enter, or the D-pad and A. Escape or B goes back.

[Pause menu](docs/screenshots/Game/Pause.png) · [Matchup](docs/screenshots/Game/Matchup.png) · [Settings](docs/screenshots/Game/Settings.png) · [Controls](docs/screenshots/Game/Controls.png)

Settings include master volume, the score strip, route lines, player names, the optional fourth marker for the running back and separate offense and defense cameras. The Space / right-click swap is under Controls. Settings save when you leave that menu. The colored underline on the score strip shows possession. Receiver names disappear at the snap. When the QB commits to a run or releases a pass, the target markers disappear.

## Gameplay cameras

Once the teams are set, use **D-pad up/down** or **Page Up/Page Down** to cycle the camera. You can also use **Pause → Settings → Offense Camera / Defense Camera**. Rushyard remembers the two choices separately. Playbook navigation and live moves still use the D-pad.

| View | Framing |
|---|---|
| Standard | Behind the team with room ahead of the passer. Follows the throw and moves in on the run. |
| Wide | A higher view for reading the formation and seeing outside routes. |
| All-22 | Keeps every active player in view in both 7v7 and 8v8. |
| Broadcast | Sideline angle with the offense moving toward screen right. Use the stick relative to the screen. |
| Zoom | A closer, lower view for ball carriers and one-on-one defense. |
| Classic | The original Rushyard camera. |

The kicking meter, hit highlights, interceptions and celebrations keep their special shots.

## Controls

The default **Football** controller layout works in 7v7 and 8v8. Choose **Pause → Controls → Pad Layout** for Classic or Classic B. When a runner has possession, hold LT and move the right stick to look around.

| Action | Keyboard and mouse | Xbox |
| --- | --- | --- |
| Move | WASD | Left stick, RT to sprint |
| Snap or next play | Space | A |
| Pass to wideouts and slot | 1 / 2 / 3 | X / B / Y |
| Pass to running back | 4 | RB |
| Handoff after snap | H | A |
| Catch in stride, gather or jump | Automatic | Automatic or X / A / Y |
| Ball carrier dive / dive for a catch | Left click | X / RB |
| Hurdle | Right click | Y |
| Spin | Space | B |
| Juke | Shift + A / S / D | Right stick left / down / right |
| Switch defender | Tab | B |
| Running flourish | L | LB |
| Throw high / throw away | — / F | LB + receiver / click right stick |
| Stiff arm / truck / protect | — / — / Left Ctrl | A / right stick up / hold RB |
| Swat / intercept | F / G | X / Y |
| Defensive Hit Stick | Left click | X |
| Hit / low dive / strip | — | Right stick up / down / RB |
| Pursuit assist / close wrap | Run into contact | Hold LB / hold A |
| Change sides before snap | V | View |

Tap for a lob, briefly hold for touch, or hold for a bullet. Receivers attempt catches automatically. Ball height, approach angle, speed and available space determine whether the receiver gathers, stays in stride or jumps. Use left click or RB to dive for an airborne pass. On a confirmed interception the camera slows and rotates toward the return. [See a high interception](docs/screenshots/Game/HighPick.jpg).

**Defensive Hit Stick** — Press **X** or left click while pursuing the ball carrier or rushing the passer. Inside 1.95 metres, running toward the target drives a shoulder through the wrap. From a standstill you step into a shorter wrap. From farther out you launch into a dive. Aim before the plant. The runner can still cut away. Right stick down forces a low dive during pursuit.

Hard impacts can shake sweat from the helmet rim, spray saliva and knock pieces of equipment loose. The biggest blows can leave blood on the turf. Drips follow the player across downs, growing smaller and less frequent over 15 seconds of live play. Drops soak into the grass and painted lines. A wet spot loses its shine before the darker stain fades.

**Hit Stick contests**

When the blue **X** appears, tap **X** on keyboard or Xbox. Each new press pulses the button and advances your lime outer ring. The red inner ring follows the opponent and the thin white ring shows time left. Holding X counts once. Player ratings affect how far each tap goes. Fill the ring first or lead when the 2.25 seconds run out.

Each eligible Hit Stick approach has a 15% chance of triggering this mini-game. Crossing hits and counters can qualify without a dive. Drop Kick and Clothesline use one round. Double Trouble has separate high and low rounds. A split means only one defender connects. Eligible contested catches also have a 15% chance of a Mossed tap contest. The camera centers on the players as soon as the prompt appears.

![Drop Kick tap race](docs/screenshots/Game/Showdown.png)

**Diving for a pass** works on either team. Press left click or RB while the ball is airborne. A reachable ball aims the dive at the point where the player can meet it. The player commits at takeoff. Glove contact can secure or tip the ball, and a tip gives other players a new chance until the ball hits the ground. If the ball is unreachable, movement input sets the dive direction. Only one AI player per team can be committed at a time. They must be within 2.65 m of a reachable interception point, or 2.35 m after a tip.

**Contact.** Trailing defenders can launch for the runner’s heels when they can reach them before the goal line. Blocking teammates and pursuing defenders can knock each other down with enough closing speed and a clear leverage advantage. Tackle breaks weigh the runner’s security and strength against the defender’s strength, tackling and impact ratings, approach angle and speed. Every tackle attempts a wrap. Stronger defenders grip harder and hold on longer, including on diving tackles. A sustained wrap can end the play on stopped progress. Slipping the grip or continuing to gain ground resets that check.

Use **F5** or **Y** on defense at the line to switch between the middle linebacker and safety. During a clean pass **Tab / B** selects the available defender nearest the intended receiver. Press **Y / G** for a two-handed interception attempt. Let go of the stick for tracking assistance. **X** uses the Hit Stick against the quarterback until release, then swats the ball in flight. Other switches follow the ball spot, projected catch point, runner or loose ball. It skips blocked, downed and committed players and keeps you in control of a possessed ball. A pulsing ring and direction marker identify the new selection.

Review [position-specific controls](docs/control-map.md) before a snap. Use **M** for slot motion or defensive cushion, **B** to add a blitzer, **F** to throw away, swat or break a block, **G** for a pick attempt, **Left Ctrl** for ball security and **L** for a flourish. Change the context bindings in Pause → Controls.

## Development

[Linux build instructions](#linux-x86-64) · [Windows build instructions](#windows-x64)

The Linux game uses Unreal Engine 5.9. Run `bash tools/ue-build.sh` to build the editor module or `bash tools/package-linux.sh` to package the game. Launch from the project root for the local SOMA worker. If it is unavailable the game uses its built-in contact response.

For the optional Linux physics optimizations, run `bash tools/field/prepare-performance.sh` after installing the controller environment or updating the graph batches. The native recovery loop uses a C++17 compiler with OpenMP. The CUDA graph export step uses the training environment. Set `RUSH_CONTACT=cpu` to build just the native helpers. Run `source tools/field/env.sh` and then `"$py" tools/field/test_worker_performance.py --pileup` for the GPU recovery benchmark. Use `"$py" tools/field/profile_game.py --skills` for a separate rendered gameplay benchmark.

Run `bash tools/check-game-flow.sh` against a packaged development build for the two field sizes. It uses temporary save directories, runs scripted downs, checks the playbook and exchanges, simulates keyboard and gamepad taps, and tests airborne dives and interception camera transitions.

[Player model sources](docs/player-models.md) · [Team ratings](docs/afd-south-ratings.md) · [Interface references](docs/game-interface.md)
## Credits

[Football helmet by Poly by Google](https://poly.pizza/m/8Htf9hrbXkE) is used under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The helmet was resized, aligned to the Blender rig, recolored and simplified for gameplay. Font license files for Anton and Barlow are in `Unreal/Rushyard/Content/Data`. Stadium and player menu art, team crests and turf were generated for this prototype. Crowd, hit and catch effects were generated with Sound. Player and equipment sources are credited in [player-models.md](docs/player-models.md).

## Build Rushyard from source

Use **Unreal Engine 5.9** on the OS you want to build for. The project targets are `RushyardEditor` for development and `Rushyard` for the standalone game. The instructions below build the game against an installed engine. Start in the repository root, the folder that contains this README.

Keep the repository layout intact. [DuelContest.h](Unreal/Rushyard/Source/Rushyard/DuelContest.h) includes [KickCandidates.h](tools/review_skeleton/KickCandidates.h) from outside the Unreal project. Keep the complete `Unreal/Rushyard/Content` folder, including the binary assets. The existing imports are ready to cook. You can skip Blender, motion extraction and training.

Both platforms use [Rushyard.uproject](Unreal/Rushyard/Rushyard.uproject), with Procedural Mesh Component enabled and Python Script Plugin enabled for the editor. [DefaultGame.ini](Unreal/Rushyard/Config/DefaultGame.ini) includes `/Game/Yard` in the cook and stages `Content/Data`. The map is `/Engine/Maps/Entry`. The game constructs the field and players at runtime, so use **Play** in the editor or launch with `-game` to see the stadium.

### Linux x86-64

Install current stable Rust with Cargo on the build machine. The packaging script builds the online helper and includes it alongside the game. Players with the packaged build do not need Rust.

Install the Linux build of UE 5.9 with its native C++ toolchain and a Vulkan graphics driver. See [Epic's Linux setup guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-quickstart-for-unreal-engine). The installed engine used here includes `v26_clang-20.1.8-rockylinux8`. The launch scripts also use Bash and GNU coreutils.

**1. Locate the engine.** Set `UE_ROOT` to the directory containing `Engine`. The scripts default to the location shown here. If the source arrived as an archive, restore the launchers' executable permissions.

```bash
export UE_ROOT="$HOME/UnrealEngine-5.9"
ls "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" \
   "$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" \
   "$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"
chmod +x "Play Rushyard.sh" "Play 8v8 Practice.sh" "Play Unreal.sh" tools/field/with-contact.sh
```

**2. Try a development run.** This compiles the editor module and starts a match directly from source.

```bash
./"Play Unreal.sh"
```

Use `./"Play Unreal.sh" --editor` to open the editor instead, or `bash tools/ue-build.sh` to compile only. Append `-NarrowEight` or `-YardDefense` to the match command for 8v8 or a defensive start.

**3. Package and launch.** Close the game and editor before rebuilding. The [packaging script](tools/package-linux.sh) runs Unreal Automation Tool and copies the credits and licenses into `Builds/OneHit/Linux/`.

```bash
bash tools/package-linux.sh && ./"Play Rushyard.sh"
```

Run `./"Play 8v8 Practice.sh"` for the narrow field. To move the build, copy the entire `Builds/OneHit/Linux/` folder and run its `./Rushyard.sh -YardThrows`. The repository launcher adds graphics defaults and starts the optional contact worker.

**4. Check both field sizes.** With the Development package in place, run `bash tools/check-game-flow.sh`. The checks need a host C++20 compiler, defaulting to `g++`. To use Clang, run `CXX=clang++ bash tools/check-game-flow.sh`. The script prints its temporary log directory at startup.

**Optional SOMA contact worker.** The built-in impact response works without the worker. The [wrapper](tools/field/with-contact.sh) looks for an existing Python environment at `$HOME/.cache/rushyard-athlete/field/venv/bin/python` and the controller at `art/Field/Controller/unified_pipeline.onnx`. Its startup message identifies which path is active. Use `RUSH_CONTACT=off ./"Play Rushyard.sh"` to test built-in contact, or `RUSH_CONTACT=cpu ./"Play Rushyard.sh"` to request CPU inference from a configured worker.

### Windows x64

Install stable Rust with Cargo and the MSVC build tools on the build machine to package the online helper.

**Windows is an unverified build path.** These commands target native Windows using Epic's [Clang support for Windows](https://dev.epicgames.com/documentation/unreal-engine/use-clang-to-build-microsoft-platforms-in-unreal-engine?application_version=5.9). Rushyard uses compiler-specific math calls such as `__builtin_sqrtf` in [Drive.h](Unreal/Rushyard/Source/Rushyard/Drive.h). Select Clang for both compilation and packaging. The [SOMA connection](Unreal/Rushyard/Source/Rushyard/PhysicalPair.cpp) is compiled only on Linux, so expect the built-in contact response on Windows.

**1. Install the Windows toolchain.** Use UE 5.9 for Windows with Win64 support. Follow [Epic's Visual Studio setup](https://dev.epicgames.com/documentation/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine). One combination listed by UE 5.9's `Engine/Config/Windows/Windows_SDK.json` is Visual Studio 2022 17.14 with MSVC 14.44.35211, the Windows 11 SDK 10.0.26100 and LLVM Clang 20.1.8. Include Desktop development with C++, Game development with C++ and the Clang tools for Windows. Keep the MSVC libraries and SDK installed when using Clang.

**2. Set the project compiler.** Create `Unreal\Rushyard\Saved\UnrealBuildTool\BuildConfiguration.xml` with the following contents. If it already exists, merge the compiler setting into the existing configuration. This [project-local configuration](https://dev.epicgames.com/documentation/unreal-engine/build-configuration-for-unreal-engine) applies to the editor and packaged targets. Recreate it if you remove the project's `Saved` folder.

```xml
<?xml version="1.0" encoding="utf-8"?>
<Configuration xmlns="https://www.unrealengine.com/BuildConfiguration">
  <WindowsPlatform>
    <Compiler>Clang</Compiler>
  </WindowsPlatform>
</Configuration>
```

**3. Build the editor module and try a match.** Open PowerShell in the repository root. Adjust the engine path, then keep this PowerShell session open for packaging.

```powershell
$UE = 'C:\Program Files\Epic Games\UE_5.9'
$Project = (Resolve-Path '.\Unreal\Rushyard\Rushyard.uproject').Path
$Batch = Join-Path $UE 'Engine\Build\BatchFiles'
$Editor = Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor.exe'
& "$Batch\Build.bat" RushyardEditor Win64 Development "-Project=$Project" -Compiler=Clang -WaitMutex -NoHotReload
if ($LASTEXITCODE -ne 0) { throw 'RushyardEditor build failed' }
& $Editor $Project -game -YardThrows -windowed -ResX=1600 -ResY=900 -log
```

Use `& $Editor $Project` for the editor UI. Confirm that UnrealBuildTool reports Clang in the build output. If it reports an unknown `__builtin_*` function, check the compiler selection and installed LLVM version first.

**4. Package the standalone game.** Close the editor and game. The following [BuildCookRun](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine) invocation mirrors the Linux Development cook and includes Windows prerequisites.

```powershell
$Archive = Join-Path $PWD.Path 'Builds\OneHit'
cargo build --locked --release --manifest-path tools/match-link/Cargo.toml --target-dir tools/match-link/target
if ($LASTEXITCODE -ne 0) { throw 'Online helper build failed' }
$Options = @(
    'BuildCookRun', "-project=$Project", '-nop4', '-platform=Win64',
    '-clientconfig=Development', '-build', '-cook', '-stage', '-pak',
    '-package', '-prereqs', '-archive', "-archivedirectory=$Archive",
    '-map=/Engine/Maps/Entry', '-unattended', '-utf8output'
)
& "$Batch\RunUAT.bat" @Options
if ($LASTEXITCODE -ne 0) { throw 'Win64 package failed' }
$Game = Join-Path $Archive 'Windows\Rushyard.exe'
Copy-Item 'tools\match-link\target\release\rushyard-link.exe' (Join-Path $Archive 'Windows\Rushyard\Binaries\Win64\') -ErrorAction Stop
if (!(Test-Path $Game)) { throw "Check the archive location in the UAT log under $Archive" }
Copy-Item -Path 'README.md','art\helmet-credit.txt','Unreal\Rushyard\Content\Data\*LICENSE.txt' -Destination (Split-Path $Game)
& $Game -YardThrows -windowed -ResX=1600 -ResY=900 -log
```

Use `& $Game -YardThrows -NarrowEight -YardDefense` to try 8v8 on defense. Keep the entire archived `Windows` directory together when moving the build. Check for `Rushyard ready` in the log, then verify that kickoff, player movement and the playbook work in both field sizes. The automated game-flow script uses Linux launchers.
