# Rushyard movement catalog

The two fields share 41 routines. Each mixes [recorded motion](expression-capture.md) with gameplay cues for ball use, signals and timing. The same move can look different when running hard, changing direction, carrying the ball, looking toward another player or joining a group.

[Watch the earlier in-engine preview](screenshots/Game/Phase6.mp4) · Silent, 30 fps. This test predates the motion capture pass. For the current recordings use the [Film Room](film-room.md).

## On the run

Use **L** or **Xbox B** in space. If you swapped action and flourish on the controller, use **LB**. Run at least 1.9 m/s. A display lasts 1.08–1.48 seconds and costs 10% of top speed while active. The first three routines can move the ball hand. The other six leave the tuck in place.

- The legs use the existing stride clock. High steps change the free leg during swing. A late input does not restart a step or move the player to a new spot.
- The upper body responds to turning and effort. The runner can look toward an ally within nine metres or acknowledge the stands.
- The move yields to protection, a hard change in direction, an imminent wrap, contact, a fall or another skill. Losing the ball also ends the display.

## After the whistle

There are 11 positive and 11 disappointed responses. The selection varies with the size of the play and the athlete’s role. The carrier or target, passer, tackler, helper and interceptor receive higher emphasis. A nearby teammate can react to the main participant.

The clock for a gesture starts when that player is upright. Delays range from 25 to 780 ms. The movement itself takes 1.64–2.31 seconds. A player still pinned or recovering can miss the window before the next play. Gaining yardage favors the offense and a lost yard favors the defense. A turnover or score overrides yardage.

## After a touchdown

| Time from score | What happens |
| --- | --- |
| 0–0.63 s | Keep the play camera during the finish. Nearby teammates brake or begin their approach. |
| 0.63 s onward | Cut to a low follow, tight helmet shot, sideline track, reverse angle or wide team view. Check other players, field limits and goal structure before using the angle. |
| First 1.4 s | The user can continue steering the scorer. The gathering moves with the finish. |
| 1.48–2.25 s | Commit the group based on who arrived. Use a solo when isolated, a partner routine with one or two teammates and a team sequence with three or more. |
| Next 3 s | The scorer leads. Participants answer from their own positions. Knee bends, hip descent, head turns and follow-through have separate timing. The ball follows the animated glove. |
| End of sequence | The group breaks toward the field. The conversion choice usually opens at 6.15 s, with a 6.5 s limit for ongoing recovery. |

Only full touchdowns schedule the group shot. A successful two-point try gets ordinary reactions. Press **Space**, **Enter** or **Xbox A** after the first 0.28 seconds to skip. The camera and movement selections have separate histories. The rotation uses its own random stream so a celebration cannot change catch or fumble rolls.

## Field contact

Studs leave two narrow channels. Sliding shoulders, knees and bodies leave broader, broken marks following the actual path. A held pose cannot continuously carve a trench. Temporary pressure fades while exposed soil lasts through the play. The shader's maximum combined displacement is about 11 mm under accumulated loads. The physics surface remains level.

The front and back of a uniform track separate grass and earth pigment. Slide direction determines the smear. Hurdles arm a small splash only after both feet clear the turf. On the first descending foot contact, specks reach the planting side of the pants and jersey hem. A diving landing uses body contact instead. The game launcher accepts `-WetField` for a wetter comparison.

## Camera and controls

Coverage keeps its opening orientation through the throw and catch. Switch defenders with **Tab** or a **right stick press** after a pass is secured to pan toward the runner over 0.4 seconds. Mouse and right-stick aim become available then. Switching in flight or after a handoff leaves the original angle in place. Interceptions retain their own slow orbit.

## Reference and verification

The [earlier frame study](film-study.md) records how the score overlay follows the landing. [WorthPlaying's review](https://www.worthplaying.com/article/2004/1/30/reviews/14963-xbox-review-nfl-street/) describes the value of showboating during play. The [NFL's group celebration example](https://www.nfl.com/videos/deuce-vaughn-ushers-rbs-to-end-zone-for-acrobatic-group-td-celebration-to-end-20) illustrates a player calling others toward the end zone. The times above are Rushyard's own design values. None of these sources supplies animation frames to the game.

Run `bash tools/check-game-flow.sh` against the Linux Development package. It checks the animation libraries, live carrier input, contact cancellation, opposite reactions, all five lenses, arrival counts, conversion handling and defensive switching. The Unreal automation test `Rushyard.Field.ContactTrails` samples the track texture directly. No automated check can establish that every pose looks natural.

## Move names

### Running flourishes

1. Pylon signal
2. Sideline wing
3. Cross-body flash
4. Bank through the line
5. Outside lean
6. Kick clear
7. Skip the wrap
8. Dip the shoulder
9. Tuck through traffic

### After the whistle

1. Double nod
2. Tap the badge
3. Chin up
4. Quiet fist pull
5. Look back salute
6. Punch the sky
7. Two sky presses
8. Power stomp
9. Take a bow
10. Hear the stands
11. No gain
12. Slow head shake
13. Hands to hips
14. Check the turf
15. Rub the helmet
16. Lost breath
17. Can't believe it
18. Throw hands down
19. Frustrated stamp
20. Ask the sky
21. Fold in half
22. Missed wrap

### Touchdowns

1. End zone fist
2. Show the catch
3. Open arms
4. Sideline spike
5. Toss to the stands
6. Shoulder to shoulder
7. Two up
8. Fist and flex
9. Spread the line
10. Goal line chorus
