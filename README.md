# Rushyard · AFD South

Launch **Play Rushyard.sh** for the main 7v7 game. **Play 8v8 Practice.sh** starts the narrow field with an extra center and deep safety. Both launchers use the same Unreal game, player controls, scoring and contact system.

[Compare fresh and worn turf, see the new stands and inspect the players](docs/field-review.html) · [Browse all four uniforms](docs/south-uniforms.html)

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

## Film room and personnel

Launch **Open Film Room.sh** and visit [the local viewer](http://127.0.0.1:8764/). Drag to orbit, scroll to zoom and press Space to pause. Left and right step by one frame. **Source** shows tracked observations beside the game. **Compare** opens the matching pre-rebuild take when available or another clip by percentage. **Grip** follows the ball up close. **Copy frame link** preserves the clip IDs and current frame. [Recording notes and controls](docs/film-room.md) describe the coverage and how to refresh it.

The active selection includes 24 [catches](docs/receiver-film.md) across eight directions, nine running flourishes, 11 positive and 11 negative post-play reactions and ten touchdown celebrations. **Source** shows which clips share a recording and how it was adapted.

Try the [stadium run](docs/film-room/OpenField.mp4), [new and previous sprint](http://127.0.0.1:8764/#RY002/140/previous), [tracked carry](http://127.0.0.1:8764/#RY148/124/source) and [jump catch](http://127.0.0.1:8764/#WR003/37/source).

During offensive play selection press **H / right stick up** or click **Personnel**. Cycle through backfield or flex alignment with specialists or a two-way lineup. On eligible passes Flex RB moves target **4 / LT + B** wide. Handoffs keep a dedicated runner. After the huddle **H / RT** hands off when a back is available.

## Match rules

- Play four three-minute quarters. The clock runs during scrimmage plays and punts or field goals, and on live kick returns. The playbook and conversion tries are untimed. An in-bounds play that keeps possession costs ten extra seconds between snaps. Use **T / LS** during the dead ball to cancel the runoff. If fewer than ten seconds remain, call timeout before leaving the whistle sequence. Each team gets three per half. The opening receiver kicks off after halftime.
- A touchdown scores six. Press **Enter / A** to kick for one or **2 / Y** to run a play from the two for two points. A field goal scores three. A scoring team kicks from its 35 after the try or field goal unless the half, game or overtime rules take over.
- A tied fourth quarter starts overtime. Each team gets a possession from the opponent's 25 and one timeout per overtime period. The game compares scores after both possessions. A tie starts another pair with the order reversed. Press **Enter / A** at the final player stat sheet for a rematch.
- The game uses arcade special teams rules. A direct kickoff touchback starts on the 35. A kickoff that first touches the landing zone and then goes into the end zone starts on the 20 if downed there. A punt touchback starts on the 20. A kickoff out the side gives the better of the 40 or the exit spot. A clean missed field goal gives the better of the kick spot or the 20. A blocked extra point ends the try. The existing player in the QB slot handles kicks.

## Special teams

**Fake field goals and fake PATs** are available in the aiming phase before starting the meter. Press **1 / X** to take the snap as the holder and pass, or **2 / Y** to run. For the pass, use the regular receiver buttons after the holder gets the ball. Getting into the end zone on a fake PAT scores two points.

On offense, click the kick option above the play cards or choose **P / LT** for punt or **K / right stick click** for field goal in the playbook. **N / B** cancels before you start the meter. Aim with the mouse, A/D or left stick. Press **Space / Xbox A** once to start, again to set power, then hit the middle of the accuracy bar. The white mark suggests power. The dotted line previews your direction. During coverage, use Tab / right stick click to switch.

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
| Reopen the book at the line | N | B |

**Wait until the team sets, then press Space or A again to snap.** Ground plays automatically run the exchange or put the QB in control on a keeper. On defense, switch defenders and move before the snap. The CPU calls plays from all seven folders and snaps on its own after a variable delay. The line of scrimmage stops an early crossing. A covered CPU quarterback can check down or scramble. After the whistle, watch players recover and react or press Space or A to return to the next call.

On a halfback pass or slot pass, wait for the exchange and use the normal pass keys. On a flea flicker, wait for the ball to come back to the QB. A hook and lateral needs the first wideout to secure the pass upright with the slot close behind. Two-point look is a formation you can also select during a regular down.

[Defensive calls](docs/screenshots/Game/Pressure.png) · [At the line](docs/screenshots/Game/Field.png)

**On defense**, move the mouse or right stick to look around before the snap, during coverage, while defending kicks and when fielding a kickoff or punt. Movement follows the camera. Switching players with **Tab / right stick press** after a completion pans toward the runner. Manual aim interrupts that pan. Interceptions keep their return orbit.

A gold and white ring marks the predicted first ground contact for passes and returnable kicks. The marker disappears on tips, loose balls and fumbles. The ball may be caught before reaching the ring. [See a kickoff return](docs/screenshots/Game/KickLanding.png).

**Running and scoring.** Press **L / B** in open space for a flourish. Cuts and contact interrupt it. Hurdle landings can kick up dirt onto the jersey. Touchdown celebrations depend on who reaches the scorer. Press **Space / A** to skip. [See the movements and timing](docs/phase-6-movement.md).

**Rushing the passer.** Choose Pressure, move your defender up to the line and attack an open lane on the snap. Run into the QB to wrap or dive with left click / RB. You can interrupt the windup until the ball leaves the hand. Bring the passer down behind the line on a passing play to record a sack. The scoreboard shows SACK, and the defender earns a stop and a sack (SK). A designed keeper is a run.

## Pause and settings

Press **Escape** or the controller **Menu** button to pause. Choose **New game** to change either team and pick offense or defense for the opening drive. Confirming the new game clears the score. Navigate with the mouse, arrow keys and Enter, or the D-pad and A. Escape or B goes back.

[Pause menu](docs/screenshots/Game/Pause.png) · [Matchup](docs/screenshots/Game/Matchup.png) · [Settings](docs/screenshots/Game/Settings.png) · [Controls](docs/screenshots/Game/Controls.png)

Settings include master volume, the score strip, route lines, receiver names, the optional fourth marker for the running back and the Space / right-click swap. Settings save when you leave that menu. The colored underline on the score strip shows possession. Receiver names disappear at the snap. When the QB commits to a run or releases a pass, the target markers disappear.

## Controls

| Action | Keyboard and mouse | Xbox |
| --- | --- | --- |
| Move | WASD | Left stick |
| Snap or next play | Space | A |
| Pass to wideouts and slot | 1 / 2 / 3 | X / LT+X / LT+Y |
| Pass to running back | 4 | LT+B |
| Handoff | H | RT |
| Catch in stride, gather or jump | Automatic | Automatic |
| Dive or dive for a catch | Left click | RB |
| Hurdle | Right click | D-pad up |
| Spin | Space | Y |
| Juke | Shift + A / S / D | D-pad left / down / right |
| Switch defender | Tab | Right stick press |
| Running flourish | L | B |
| Change sides before snap | V | View |

Tap for a lob, briefly hold for touch, or hold for a bullet. Receivers attempt catches automatically. Ball height, approach angle, speed and available space determine whether the receiver gathers, stays in stride or jumps. Use left click or RB to commit to a dive. On a confirmed interception the camera slows and rotates toward the return. [See a high interception](docs/screenshots/Game/HighPick.jpg).

**Hit Stick contests**

When the blue **X** appears, tap **X** on keyboard or Xbox. Each new press pulses the button and advances your lime outer ring. The red inner ring follows the opponent and the thin white ring shows time left. Holding X counts once. Player ratings affect how far each tap goes. Fill the ring first or lead when the 2.25 seconds run out.

Only special Hit Stick attacks trigger this mini-game, including crossing hits and counters without a diving approach. Drop Kick and Clothesline use one round. Double Trouble has separate high and low rounds. A split means only one defender connects. Mossed catches, normal tackles and highlight replays resolve automatically.

![Drop Kick tap race](docs/screenshots/Game/Showdown.png)

**Diving for a pass** works on either team. Press left click or RB while the ball is airborne. A reachable ball aims the dive at the point where the player can meet it. The player commits at takeoff. Glove contact can secure or tip the ball, and a tip gives other players a new chance until the ball hits the ground. If the ball is unreachable, movement input sets the dive direction. Only one AI player per team can be committed at a time. They must be within 2.65 m of a reachable interception point, or 2.35 m after a tip.

**Contact.** Trailing defenders can launch for the runner’s heels when they can reach them before the goal line. Blocking teammates and pursuing defenders can knock each other down with enough closing speed and a clear leverage advantage. Tackle breaks weigh the runner’s security and strength against tackling and impact ratings, approach angle and speed. A sustained wrap can end the play on stopped progress. Slipping the grip or continuing to gain ground resets that check.

Use **F5** or **Y** on defense at the line to switch between the middle linebacker and safety. **Tab / right stick click** selects the nearest available teammate to the ball spot, projected catch point, runner or loose ball. It skips blocked, downed and committed players and keeps you in control of a possessed ball. A pulsing ring and direction marker identify the new selection.

Review [position-specific controls](docs/control-map.md) before a snap. Use **M** for slot motion or defensive cushion, **B** to add a blitzer, **F** to throw away, swat or break a block, **G** for a pick attempt, **Left Ctrl** for ball security and **L** for a flourish. Change the context bindings in Pause → Controls.

## Development

[Linux build instructions](#linux-x86-64) · [Windows build instructions](#windows-x64)

The Linux game uses Unreal Engine 5.9. Run `bash tools/ue-build.sh` to build the editor module or `bash tools/package-linux.sh` to package the game. Launch from the project root for the local SOMA worker. If it is unavailable the game uses its built-in contact response.

For the optional Linux physics optimizations, run `bash tools/field/prepare-performance.sh` after installing the controller environment. The native recovery loop uses a C++17 compiler with OpenMP. The CUDA graph export step uses the training environment. Set `RUSH_CONTACT=cpu` to build just the native helpers. Run `source tools/field/env.sh` and then `"$py" tools/field/test_worker_performance.py --pileup` for the GPU recovery benchmark. Use `"$py" tools/field/profile_game.py --skills` for a separate rendered gameplay benchmark.

Run `bash tools/check-game-flow.sh` against a packaged development build for the two field sizes. It uses temporary save directories, runs scripted downs, checks the playbook and exchanges, simulates keyboard and gamepad taps, and tests airborne dives and interception camera transitions.

[Player model sources](docs/player-models.md) · [Team ratings](docs/afd-south-ratings.md) · [Interface references](docs/game-interface.md)
## Credits

[Football helmet by Poly by Google](https://poly.pizza/m/8Htf9hrbXkE) is used under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The helmet was resized, aligned to the Blender rig, recolored and simplified for gameplay. Font license files for Anton and Barlow are in `Unreal/Rushyard/Content/Data`. Stadium and player menu art, team crests and turf were generated for this prototype. Crowd, hit and catch effects were generated with Sound. Player and equipment sources are credited in [player-models.md](docs/player-models.md).

## Build Rushyard from source

Use **Unreal Engine 5.9** on the OS you want to build for. The project targets are `RushyardEditor` for development and `Rushyard` for the standalone game. The instructions below build the game against an installed engine. Start in the repository root, the folder that contains this README.

Keep the repository layout intact. [DuelContest.h](Unreal/Rushyard/Source/Rushyard/DuelContest.h) includes [KickCandidates.h](tools/review_skeleton/KickCandidates.h) from outside the Unreal project. Keep the complete `Unreal/Rushyard/Content` folder, including the binary assets. The existing imports are ready to cook. You can skip Blender, motion extraction and training.

Both platforms use [Rushyard.uproject](Unreal/Rushyard/Rushyard.uproject), with Procedural Mesh Component enabled and Python Script Plugin enabled for the editor. [DefaultGame.ini](Unreal/Rushyard/Config/DefaultGame.ini) includes `/Game/Yard` in the cook and stages `Content/Data`. The map is `/Engine/Maps/Entry`. The game constructs the field and players at runtime, so use **Play** in the editor or launch with `-game` to see the stadium.

### Linux x86-64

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
$Options = @(
    'BuildCookRun', "-project=$Project", '-nop4', '-platform=Win64',
    '-clientconfig=Development', '-build', '-cook', '-stage', '-pak',
    '-package', '-prereqs', '-archive', "-archivedirectory=$Archive",
    '-map=/Engine/Maps/Entry', '-unattended', '-utf8output'
)
& "$Batch\RunUAT.bat" @Options
if ($LASTEXITCODE -ne 0) { throw 'Win64 package failed' }
$Game = Join-Path $Archive 'Windows\Rushyard.exe'
if (!(Test-Path $Game)) { throw "Check the archive location in the UAT log under $Archive" }
Copy-Item -Path 'README.md','art\helmet-credit.txt','Unreal\Rushyard\Content\Data\*LICENSE.txt' -Destination (Split-Path $Game)
& $Game -YardThrows -windowed -ResX=1600 -ResY=900 -log
```

Use `& $Game -YardThrows -NarrowEight -YardDefense` to try 8v8 on defense. Keep the entire archived `Windows` directory together when moving the build. Check for `Rushyard ready` in the log, then verify that kickoff, player movement and the playbook work in both field sizes. The automated game-flow script uses Linux launchers.
