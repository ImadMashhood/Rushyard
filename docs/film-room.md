# Rushyard film room

## Watch the 65 revised movements

These silent reviews show the Film Room model playing back poses recorded in Unreal. The catch reel runs at half speed. All other reels run at game speed.

| Review | What to compare |
| --- | --- |
| [22 post-play reactions](../outputs/PostPlayReview.mp4) | 11 positive and 11 disappointed reactions, paired for review |
| [24 catches](../outputs/CatchReview.mp4) | Gather, catch in stride and jump from each of eight directions |
| [Nine running flourishes](../outputs/FlourishReview.mp4) | Three at a time with the running stride and ball carry active |
| [Ten touchdowns](../outputs/TouchdownReview.mp4) | Five solo, three paired and two group celebrations |

The [expression credits](expression-capture.md) document the 23 tracked player sequences used for the 41 flourishes, reactions and scores. The [receiver notes](receiver-film.md) document the nine source windows used for the catches. The game also uses mirroring, retiming, authored poses, hand placement and physical responses.

## Review one movement

Run `./"Open Film Room.sh"` from the game directory, then open [Film Room](http://127.0.0.1:8764). The server listens only on this computer. Start it again if you restart the computer. The viewer uses local files and a WebGL 2 browser. It needs no game process or Python training environment.

[Open a catch at contact](http://127.0.0.1:8764/#WR003/37/source) · [Compare on the ground and in the air](http://127.0.0.1:8764/#WR001/37/WR003) · [See the full dive and get-up](http://127.0.0.1:8764/#RY011/104)

[![Running review](screenshots/Game/FilmRoom.jpg)](http://127.0.0.1:8764/#RY148/124/source)

The [stadium video](film-room/OpenField.mp4) shows the packaged Linux game running a controlled acceleration, open sprint, cut and stop. Its first frame is frame 12 of [RY148](http://127.0.0.1:8764/#RY148/12). This 60 fps silent render uses a tracking camera for review. It does not measure live frame rate.

## Review a play

1. Filter by category, motion name or short ID. Pause with Space or tap the play button. Frame numbers start at zero. Use the scrubber or arrow keys to find first contact.
2. Drag to orbit or pinch or scroll to zoom. Side, Front and Rear align to the field. Use the player selector to follow one athlete through a group shot.
3. Toggle Player, Skeleton, Contact and Ball independently. The contact spheres approximate secondary collisions on the core 21 joints. The helmet uses the head marker. The actual solver has a separate helmet transform and its own primary tackle physics.
4. **Grip** follows the recorded football, including incoming passes. The viewer uses the game football and the logged rotation. On **Compare** select another take or use “Before rebuild” for an unchanged assignment. Reassigned slots have no automatic before view. The two panes display the same fraction of each take. For different durations, read each frame number separately. Copy frame link pauses and stores the selection.
5. **Source** pairs the current frame with its reference. The sprint uses measured stride time. Gesture tracks use their active phase. Catch reference frames line up at hand contact. When source frames are available, **Overlay** turns the joint tracing on and off. HOLD marks an endpoint outside the observed window. The source pane shows the recording, frame numbers and frame rate. Open Tracking notes to inspect occlusions and links to extra footwork or partners when available. STUDY marks frames beyond the trusted tracking window. A playback multiplier identifies retimed footage. Mirrored catches retain the original camera view and identify the mirror in the caption. An orange segment indicates low detector confidence. Source cameras, body proportions, direction and depth can differ from gameplay. For the original footage or lab take, follow the source link in the strip.
6. **Separate studies** let you inspect the carry, block, contested catch, get-up, dive, hurdle and throwing mechanics against a chosen clip. Those comparisons simply align the duration of each shot. They do not imply the game was trained on that pair of frames. The readout shows horizontal pelvis speed, planted foot, physical blend and, when disturbed, balance remaining. The balance value is the game's estimate of how much control the athlete has left after a hit.

## Inspect a catch

There are 24 receiver trials. Select a direction and a movement above the player. Changing either keeps the current tick, so you can pause on contact and inspect all three approaches to the same pass. **Contact · F 37** pauses at the planned meeting point, even for a miss. The result comes from the completed recording. The orange mark on the timeline is a review marker.

| Direction | Ground gather | Ground moving | Jumping |
|---|---|---|---|
| Ahead | [WR001](http://127.0.0.1:8764/#WR001/37/source) | [WR002](http://127.0.0.1:8764/#WR002/37/source) | [WR003](http://127.0.0.1:8764/#WR003/37/source) |
| Front right | [WR004](http://127.0.0.1:8764/#WR004/37/source) | [WR005](http://127.0.0.1:8764/#WR005/37/source) | [WR006](http://127.0.0.1:8764/#WR006/37/source) |
| Right | [WR007](http://127.0.0.1:8764/#WR007/37/source) | [WR008](http://127.0.0.1:8764/#WR008/37/source) | [WR009](http://127.0.0.1:8764/#WR009/37/source) |
| Back right | [WR010](http://127.0.0.1:8764/#WR010/37/source) | [WR011](http://127.0.0.1:8764/#WR011/37/source) | [WR012](http://127.0.0.1:8764/#WR012/37/source) |
| Behind | [WR013](http://127.0.0.1:8764/#WR013/37/source) | [WR014](http://127.0.0.1:8764/#WR014/37/source) | [WR015](http://127.0.0.1:8764/#WR015/37/source) |
| Back left | [WR016](http://127.0.0.1:8764/#WR016/37/source) | [WR017](http://127.0.0.1:8764/#WR017/37/source) | [WR018](http://127.0.0.1:8764/#WR018/37/source) |
| Left | [WR019](http://127.0.0.1:8764/#WR019/37/source) | [WR020](http://127.0.0.1:8764/#WR020/37/source) | [WR021](http://127.0.0.1:8764/#WR021/37/source) |
| Front left | [WR022](http://127.0.0.1:8764/#WR022/37/source) | [WR023](http://127.0.0.1:8764/#WR023/37/source) | [WR024](http://127.0.0.1:8764/#WR024/37/source) |

A trial is one in-game situation. Several situations can use one source window, with different alignment, mirroring, reach or travel. The timed source identifies the window and its original contact frame. Some windows are 2D skeleton observations only. The source strip gives the footage credit for replay frames. For background on attribution and reuse, see the [DVIDS FAQ](https://www.dvidshub.net/about/faq) and [visual information policy](https://www.dvidshub.net/about/copyright). No military endorsement is implied.

## Animation approach

[Street League Football's developer](https://streetleaguefootball.itch.io/street-league-football) lists Godot and describes live interactions between the ball and the bodies. The [Steam page](https://store.steampowered.com/app/5610820/Street_League_Football/) describes the same physics emphasis. Neither page specifies the internal solver or a pose database. Rushyard remains an Unreal project. It uses measured human motion during movement, solves reach and grip against the ball, and hands dives and high-load contacts to the existing physical controller. The receiver's ratings and catch probability still matter.

- [Running, changes of direction and dive recovery](stride-dynamics.md)
- [Catches, throws and hand measurements](receiver-film.md)
- [Reactions, scoring and special teams](expression-capture.md)
- [New Army football tracks and credits](../Training/references/field/README.md)
- [GEM-X agility sources](../Training/references/agility/README.md) and [hurdle attribution](../Training/references/hurdle/README.md). The cropped hurdle reference is by FISUTV under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/).

The controller runs on the primary bodies and can keep separate recoveries alive. The other players use swept body volumes and a balance state driven by foot support, relative closing speed, bracing and the player's security rating. A hard secondary impact can put a player into their own fall. A light brush allows continued movement. Physical simulation still covers selected interactions, and interpenetration can occur between mesh surfaces outside those volumes.

| Recordings | What to look for |
|---|---|
| [Starts, cuts and sprints](http://127.0.0.1:8764/#RY001/129/RY002) | RY001–005 cover seven seconds each. Compare different strides, foot plants and pad movement. RY006–011 cover cuts, spin, hurdle and dive. |
| [Carrying flourishes](http://127.0.0.1:8764/#RY012/78/source) | RY012–020 cover nine running gestures. |
| [Reactions](http://127.0.0.1:8764/#RY043/66/RY068) | RY042–052 cover eleven positive reactions. RY067–077 cover eleven negative reactions. |
| [Solo](http://127.0.0.1:8764/#RY092/91/source), [pair](http://127.0.0.1:8764/#RY097/91/source) and [team](http://127.0.0.1:8764/#RY100/91/source) | The ten touchdown recordings use RY092–101. The label describes the ball action. |
| [Block and missed block](http://127.0.0.1:8764/#RY146/59/RY147) | RY142–147 include kickoff, punt, field goal, extra point and two rush outcomes. |
| [7v7 and 8v8 coverage](http://127.0.0.1:8764/#GM72/95/GM82) | GM71–73 and GM81–83 are different views or segments of one pass per width. |
| [Exchanges](http://127.0.0.1:8764/#PB910/54) and [contact](http://127.0.0.1:8764/#PB930/44) | PB910–921 show 12 playbook setups. PB930–931 show a sack and a double team. The review uses the external worker. The separate playbook regression test isolates play logic with that worker disabled. |
| [Catch comparisons](http://127.0.0.1:8764/#WR023/37/WR024) | WR001–024 are current 60 Hz trials. The marker denotes the scheduled contact. A recorded miss stays visible. |
| [Gesture source](http://127.0.0.1:8764/#RY015/68/source) and [carry reference](http://127.0.0.1:8764/#RY148/124/source) | The source strip distinguishes lab motion capture, 2D observations and film with tracked joints. |
| [Historical motion studies](http://127.0.0.1:8764/#AB31/70/AB35) | AB11–65 are earlier reference experiments. Their ball rotation is reconstructed from travel. |

The catalog has 103 current Unreal captures or excerpts and 30 clearly labeled historical motion studies. Gaps in the RY series preserve the IDs of unchanged scenarios. “Before rebuild” is available only for unchanged movement, game, exchange and kick assignments that match the recorded title, category and cast. The earlier takes lack finger data. The new captures include all 30 finger joints, both feet, the actual ball and a 60 Hz clock. The viewer uses a simplified jersey mesh. See the stadium render for actual materials, shadows and field lighting. The [motion index](http://127.0.0.1:8764/registry.html) also includes ideas without a recorded animation.

## Lineups and ball handling

The two-way option draws from the seven-player structure described in [Stadium Talk’s NFL Street review](https://stadiumtalk.com/s/best-sports-video-games-39f7afc421914b16/). Rushyard keeps the existing three receiver targets and two blockers. On defense, the quarterback rotates to deep coverage, the three receivers cover the wideouts and slot, the back takes the underneath assignment, and the two blockers rush. The eighth player fills center and deep help on the narrow field. Specialists remain the default.

[Choose personnel](screenshots/Game/FlexBack.png) with H or right stick up while calling offense. Flex moves the back wide on eligible passes. Routes that require a handoff, relay, screen to the back or play fake retain their exchange point. [Choose a fake](screenshots/Game/FakeGoal.png) with 1 or X for pass and 2 or Y for run before starting the meter. The snap plays out before the holder takes control. CPU play choices and the 1.65–3.05 second wait are independent of the local snap button.

See [the stride measurements](stride-dynamics.md) for running inputs and limits. The ball follows the final arm pose with clearance for the glove and forearm. During a score a separate dead ball inherits filtered hand velocity, may release, bounce and settle, and cannot trigger a turnover.

## Checks and reproduction

- Run `tools/check-game-flow.sh` for the game and portable movement tests. The pad test sweeps a grid of synthetic hit and miss cases and times 120 candidate pairs. That timing only measures the overlap calculation.
- Run `tools/film-room/rebuild.sh` after installing a Development build. It uses isolated profiles and the existing Node dependencies. The viewer checks for new recordings on focus and every 30 seconds while visible. An older tab without this feature needs a one-time refresh. The Python field environment needs NumPy. The existing snapshot in `docs/film-room/previous` is preserved. To regenerate the video use `tools/film-room/record-stadium.sh` on a machine that can render the packaged game. DVIDS and FISUTV source sheets use the silent local copies identified in `tools/film-room/references.py`. Cleared local gesture and reception clips belong under `~/.cache/rushyard-athlete/film-evidence/exp/` and `receiving/`. The viewer falls back to tracked joints when footage is unavailable.
- Run `python3 tools/film-room/audit.py` to verify hashes, frame counts, selected grip distances, score releases and contact disagreements. It compares projected hip spacing with sampled 3D volumes. Disagreements identify frames to inspect, not confirmed missed tackles. The live game uses swept tests and also considers prior motion and the primary pair.
- With the server running, use `node tools/film-room/check.cjs` to exercise desktop and mobile layout, playback, comparison, controls and search in Chrome. Run `node tools/film-room/reload-check.cjs` to simulate an old tab, mismatched data and a truncated recording, then open every clip.

### What the checks cover

The audit verifies the 24 receiver trials and their source event indices. It reports the number of distinct catch windows separately. The field checks measure toe travel in consecutive tagged support windows, which excludes flight. A low foot during a transition can still move. The dive check verifies the pelvis descends and rises and flags abrupt arm rotations. The grip audit samples finger centers against a fitted football surface, excluding glove thickness. These controlled tests can reveal motion problems. They cannot establish a live catch probability or an overall percentage match to real football.
