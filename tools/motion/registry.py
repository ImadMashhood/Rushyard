"""Build or verify the offline Rushyard motion registry with Python 3.10+.

    python3 tools/motion/registry.py
    python3 tools/motion/registry.py --check

The Markdown inventory owns the IDs. Support is a manual C++ review, never
inferred from names, generic movement, gameplay triggers or planned exits.
Rebuild after changing the inventory or the specific support evidence below.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / 'Unreal/Rushyard/Source/Rushyard'
OUTPUT = ROOT / 'art/MotionLab/registry.json'
VIEW = ROOT / 'docs/motion-registry.html'
LAB = ['Sprint', 'Cutback', 'Pass release', 'Reception', 'Wall vault', 'Pursuit', 'Sprint brake', 'Pocket slide',
       'Spin', 'Hurdle', 'Stiff arm', 'Pass protection', 'Wrap escape', 'Assisted tackle',
       'After the whistle', 'Pressured pass', 'Injury', 'Recovery']
LEGEND = {
    'calibrated': 'An authored movement uses measurements from multiple filmed actions.',
    'authored': 'A procedural pose or blend covers at least part of this action.',
    'scripted': 'The fourth-down showcase stages this action at a set time.',
    'planned': 'No dedicated animation is confirmed here. Shared motion may still play.'
}


def support():
    result = {}

    def add(ids, cue, note, drill=None, kind='authored', source='PlayerMotion.cpp'):
        if cue not in (GAME/source).read_text():
            raise ValueError(f'Check {ids} against {source}. Missing {cue!r}')
        for key in ids.split():
            if key in result:
                raise ValueError('Duplicate assessment for '+key)
            result[key] = dict(status=kind, evidence=note, source=source, symbol=cue, drill=drill)

    add('QP08', 'Bounce', 'Pocket rhythm lifts and lowers the torso while both palms steady the ball.', 3, source='AirBody.inl')
    add('QP09', 'Sight', 'A helmet sweep leads the shoulder turn. The rig has no separate eye control.', 3, source='AirPose.inl')
    add('QP11 QP14 QP15', 'PassCue.roll', 'Lateral velocity opens the torso to either side and keeps the passer facing downfield. The feet share the movement gait.', source='AirHeading.inl')
    add('QP13 TH08', 'PassCue.retreat', 'Pressure and backward velocity alter lean and the finishing hand height. There is no separate back-foot landing clip.', source='AirBody.inl')
    add('TH02 TH03', 'LoadTime', 'The measured median plant-to-release interval scales with flight duration. The short and deep adjustments are authored.', kind='calibrated', source='AirMotion.h')
    add('TH05 TH06', 'PassCue.roll', 'Velocity across the launch lane shifts torso twist and lean on rollout throws.', source='AirBody.inl')
    add('TH09 TH10', 'ForwardSlot', 'A free throwing side lowers the elbow under interior pressure. A crowded side raises the release.', source='AirGrip.inl')
    add('PR01', 'G.pressuredRelease', 'A passer who frees the ball from a live wrap shortens the windup. Nearby rushers also alter arm extension.', source='AirMotion.h')
    add('PR04 PR05', 'PassCue.side', 'The quarterback leans away and changes slot according to the side of the nearest rusher. There is no wrist impact simulation.', source='AirBody.inl')
    add('RC02 RC03 RC04', 'C.height', 'The running back receives low, with other targets ranging from chest to overhead. Height bands use 2D wrist measurements from six catches. Lane selection is authored.', kind='calibrated', source='AirMotion.h')
    add('RC05', 'Scoop', 'Hips sink and fingers turn up underneath a low throw. Stride is still shared.', source='AirBody.inl')
    add('RC06 RC07 RC08 RC09', 'Across', 'Corrected wrist targets follow moving shoulders. Crossing angle and projected separation determine hand lead.', 4, source='AirGrip.inl')
    add('RC10 RC11', 'DeltaYaw', 'The running path limits hip rotation while the chest and helmet turn toward the incoming lane.', source='AirHeading.inl')
    add('CT04 CT07', 'Opposite', 'One defender raises a hand toward the receiver’s solved palms. The receiver reaches higher in traffic. They do not share possession.', source='AirGrip.inl')
    add('DR02', 'Arrival.missed', 'Long misses stay on the flight path while the receiver reaches and comes up short.', source='AirBall.inl')
    add('RT01', '13*Start', 'The receiver leans out of the stance and rises over the first strides.', source='AirBody.inl')
    add('RT09 RT10 RT11 RT17', 'Tangent', 'The upcoming route tangent loads the hips and turns the shoulders into the actual slant, out, in or cross. The footwork shares one gait.', source='AirBody.inl')
    add('RT25', 'C.reach', 'Hands leave the running cycle in the final quarter second of flight.', 4, source='AirMotion.h')
    add('MV02', 'Slow =', 'A reduced sweep and lower clearance blend into the running cycle. Test gradual stick movement.', 7)
    add('MV06 MV18', 'StartLean', 'Starting and restarting put weight over the accelerating leg.', 7, source='Locomotion.inl')
    add('MV07 MV08 MV09 MV17', 'M.BackStep', 'Motion relative to facing reverses the foot sweep or shortens lateral steps while keeping the upper body open.', 8)
    add('MV11 MV12', 'Brake =', 'Rapid speed loss shifts the torso back, flexes the knees and opens the arms.', 7, source='Locomotion.inl')
    add('MV14 MV29 RU06', 'M.PlantTime', 'Seven shuttle drills informed the loaded turn and compression. The outside leg opens and the trunk changes lean. Ground locking remains approximate.', 2, 'calibrated', 'Locomotion.inl')
    add('MV28', 'M.Anchor[K]', 'A temporary world-space toe anchor resists sliding, with a reach limit and release into swing.', 1)
    add('MV23 RU17', 'KneeLead', 'The leading knee lifts above the approach and the trail leg folds. The apex defeats a low dive.', 10)
    add('WL04 MV25', 'Absorb =', 'Compression follows the last airborne tick of a vault or hurdle.', 5, source='Locomotion.inl')
    add('RU14', 'SpinYaw', 'The player turns once while protecting the ball. A single waist hold may release.', 9)
    add('RU03', 'WrapWeight', 'The off hand tightens in a live hold. The second palm has no explicit ball constraint.', 6, source='AthleticArms.inl')
    add('RU16', 'PalmOut', 'The free arm extends and retracts over the contact window. Contact is range based.', 11, source='AthleticArms.inl')
    add('ST02', 'PowerStep', 'An active power window changes pace and forward drive.', source='Locomotion.inl')
    add('GR08 GR09 GR11 GR12', 'GettingUp', 'Get-ups blend the downed pose through a knee lift and hand brace. No hard hand-to-ground attachment.', 13)
    add('WH04 WH07 WH08 WH09 WH13 WH14', 'WhistleCue', 'Players signal after a first down or incomplete pass, raise an arm on a sack and respond as a group on touchdowns.', source='AthleticArms.inl')
    add('FT06', 'Game.follow', 'An arm guard blends into the timed follow-up window.', 15, source='AthleticArms.inl')
    add('IN01 IN02', 'Breathless', 'A depleted stamina meter lowers the chest and arms.', source='AfterPlay.inl')
    add('IN04 IN05 IN07 IN08 IN09', 'Region==', 'Shoulder, ribs, knee and ankle cues change the pose after contact. The selected region is a cosmetic variation.', 17, source='AfterPlay.inl')
    add('IN11 IN14 IN19', 'out[side][m[patient].id]', 'An unavailable player stays down and a reserve replaces them for the next snap. No walk-off scene.', 17, source='Drive.h')
    add('IN15', 'SIDELINE   /   RECOVERY', 'The timing prompt uses the active injury state and remaining attempts.', source='YardScreens.cpp')
    add('IN16 IN17', 'Better', 'A successful result lifts the torso. A missed boost lowers it. Form follows the timing score.', 18, source='AfterPlay.inl')
    add('ID01 ID02 ID03', 'Bulk', 'Power and speed ratings affect posture and stride timing. Linemen take a wider stance.', source='Locomotion.inl')
    add('ID05 ID06', 'Sight', 'Head direction follows the ball and finger curl changes through a catch.', 4, source='AirPose.inl')
    add('MV05', 'Sprint', 'Sprint curves drive the legs and upper body. Compare the projected feet against the ground across the full stride.', 1, 'calibrated')
    add('MV01', 'Breath', 'Breathing offsets move the head and torso between steps.')
    add('MV03 MV04', 'M.Pace', 'Speed blends one running cycle. Jog and run share the same underlying pose generator.', 1)
    add('MV13 MV16', 'M.Cut', 'The body leans into a change in heading. There is no separate foot-plant clip for each angle.', 2)
    add('RU11', 'Juke', 'A timed dodge lowers the hips, tilts the shoulders and opens the free arm.', 2)
    add('TH01', 'RushAir::ReleaseTime', 'The passer loads, steps and extends over a measured interval.', 3, 'calibrated')
    add('TH17', 'FollowThrough', 'The arm crosses the body after the release.', 3)
    add('RC01 SE01', 'ReceiveSpot', 'The measured reach and pull guide the transition to a tuck.', 4, 'calibrated', 'AirGrip.inl')
    add('SE03', 'CatchPoint', 'The ball blends from the hands to the carrying side as the running cycle continues.', 4)
    add('RU02', 'Carry', 'The throwing-side arm cradles the football while the opposite arm swings.', 2)
    add('PS06 PS10', 'M.Set', 'The ready blend crouches players and adjusts line stance width. These share the pre-snap solver.')
    add('WL02 WL03', 'Plant', 'A wall-side knee lifts and the runner banks into a vault. Check shoe support on the boards.', 5)
    add('WL05', 'Bounced', 'The normal release feeds a reflected ball path. The throwing motion is shared.')
    add('PU04', 'M.Drive', 'The approaching defender pitches forward and brings both arms around the carrier.', 6)
    add('PU05', 'M.Dive', 'Defensive dive blends torso pitch, reaching arms and trailing lower legs.')
    add('GR06 GR07', 'M.Fall', 'Grounded poses distinguish carrier from defender. Get-ups are not implied.', 6)
    add('WH11', 'Game.after * 10', 'Raised arms and a short bounce play on scoring.')
    add('FT04', 'Smash', 'An elbow swing and the receiving player’s flinch share an impact timer.')
    add('TK01 UP02', 'GripGoal', 'Reach-limited arm IK closes around the live belt position. The scripted showcase retains its timed hold.', 6, source='ContactGrip.inl')
    add('TK02 TK03 TK04', 'EntryHeading', 'Entry angle separates side, diagonal and trailing wraps. The defender turns into the grip as the runner resists rotation.', source='ContactPose.inl')
    add('TK05', 'LowGrip', 'A dive captures low and drives both wrists below the moving belt. The anchors approximate the upper thighs.', source='ContactGrip.inl')
    add('UP01', 'ContactShock', 'Incoming relative speed changes the torso recoil and knee compression before the pair settles.', 6, source='ContactPose.inl')
    add('UP03 UP04 UP06 UP07', 'bindTackler', 'Shared movement uses entry momentum, runner intent, contact direction and leverage. An off-axis grip pulls across the line of travel.', source='ContactPhysics.inl')
    add('UP05 UP17', 'wrap.stopped', 'A slow, even standstill can reach the whistle with both players upright and no late hit.', source='ContactPhysics.inl')
    add('BR04 BR07 BR09 BR12', 'releaseGrip', 'A timed turn or sufficient drive can peel off a single grip. The defender spills and the runner recovers. There is no individual wrist peeling.', source='ContactPhysics.inl')
    add('DN01 DN03 DN04', 'SideLoad', 'The impact angle carries the runner backward, rolls the hip or pulls the torso forward. All three share the grounded pose.', 6, source='ContactPose.inl')
    add('MT02 MT04', 'wrap.support', 'A helper arriving on an open side joins low, redirects the moving pair and accelerates the loss of balance.', source='ContactPhysics.inl')
    add('MT10', 'wrap.help < 7', 'Unengaged pursuers steer to a stopping radius once two defenders have secured the carrier.', source='Drive.h')
    add('BK01 BK02', 'm[i + 7].p', 'The two line slots mirror the pass rush from inside the pocket and step up toward contact. Footwork is shared.', source='Drive.h')
    add('BK03 BK05 BK06', 'FacingPads', 'Players turn toward their recorded partner. The first strike lowers the hips, then the leverage difference biases lean.', source='ContactPose.inl')
    add('BK04 BK09 BK10 RS03', 'resolveBlocks', 'A linked blocker and rusher share drive and lateral movement until release. The ball commitment changes drive and hold time.', source='ContactPhysics.inl')
    add('BK07 RS10', 'ClearEdge', 'A timed shoulder rotation and lateral step separate the pair. Recovery delays another grip.', source='ContactPose.inl')
    add('RS05', 'Swimmer', 'The edge rusher raises the outside hand as the blocker releases. This uses an approximate pad target.', source='ContactGrip.inl')
    add('RS01', 'BurstOff', 'The first rush step leans the torso forward and lowers the hips.', source='ContactPose.inl')
    add('CV01 CV03 CV04', 'Mirror', 'Short coverage squares the chest, then opens the hips when the cushion closes. Foot placement still uses the running cycle.', source='ContactPose.inl')
    add('CV07 CV10', 'Safety guards', 'The safety maintains a deep cushion and the zone call drops coverage into lanes. These share the locomotion solver.', source='Drive.h')
    add('PU01 PU03', 'Pursue the near hip', 'Approach distance controls the lead and the safety widens its angle for a trailing pursuit.', 6, source='Drive.h')
    add('PU08 PU15', 'a.down = .51f', 'An unsuccessful dive becomes a short grounded state before the shared recovery pose and pursuit resume.', source='Drive.h')
    add('FT07 FT08', 'Bone(0).InverseTransformPosition(Held)', 'The helmet moves to the attacking hand for the swing. Removal is simplified.')
    add('QP01 EX01', 'SnapTime', 'A timed ball transfer connects the center position to the quarterback. The center lacks independent finger motion.', 3, source='AirBall.inl')
    add('FT09 FT10', 'Kneel', 'The defender rises while the runner braces during the button window.', kind='scripted')
    add('FT12 FT13 FT14 FT15 FT16', 'KickThigh', 'The kick, planted leg, recoil and recovery share one timeline around the cutaway.', kind='scripted')
    add('XR01 XR13', 'ContactView', 'The camera uses the stored helmet transform for the move into and out of the insert.', kind='scripted', source='FourthDown.cpp')
    add('XR02', 'Scan[Frame]', 'A prepared skull insert occupies the impact window.', kind='scripted', source='FourthHUD.cpp')
    for drill, ids in [(12,'BK01 BK02 BK03 BK04 BK05 BK06 BK07 BK09 BK10 RS01 RS03 RS05 RS10'),
                       (13,'BR04 BR12'),(14,'MT02 MT04'),(15,'FT04 FT07 FT08'),(16,'PR01')]:
        for key in ids.split():
            result[key]['drill']=drill
    return result


def check(ok, msg):
    if not ok:
        raise ValueError(msg)


def generate(path):
    text = path.read_text()
    inventory = dict(re.findall(r'^- \[([^\]]+)\]\(#[^)]+\) \((\d+)\)$', text, re.M))
    check(len(inventory) == 32, 'Expected 32 categories')
    records = {}
    supported = support()
    section = None
    for line in text.splitlines():
        if line.startswith('## '):
            section = line[3:]
        if not line.startswith('| ') or line.startswith('| ID |'):
            continue
        key, title, cue, exit_, fmt, priority = map(str.strip, line[1:-1].split('|'))
        check(key not in records and re.fullmatch(r'[A-Z]{2}\d{2}', key), key)
        check(section in inventory and all([title, cue, exit_, fmt, priority]), key)
        check(fmt in {'Solo','Pair','Loop','Pair loop','Group','Layer'}, key)
        records[key] = dict(id=key, category=section, name=title.strip('*'), cue=cue,
                            exit=exit_, format=fmt, priority=priority, status='planned')
        records[key].update(supported.get(key, {}))
    check(set(supported) <= records.keys(), 'Unknown reviewed IDs')
    check(len(records) == 582, 'Expected 582 requirements')
    check(Counter(r['priority'] for r in records.values()) == dict(Core=228, Depth=293, Arcade=61), 'Priorities changed')
    check(Counter(r['category'] for r in records.values()) == {k:int(v) for k,v in inventory.items()}, 'Category count mismatch')
    sequences = []
    for part in text.split('## Example sequences\n')[1].split('## Variation and review')[0].split('### ')[1:]:
        title, first, cue, last, note = (line for line in part.splitlines() if line.strip())
        before, after = [re.findall(r'\b[A-Z]{2}\d{2}\b', line) for line in (first,last)]
        check(before and after and set(before + after) <= records.keys(), 'Bad sequence '+title)
        sequences.append(dict(name=title, before=before, after=after,
                              cue=cue.split(' — ')[1], note=note.removeprefix('- ')))
    check(len(sequences) == 24, 'Missing sequence')
    return dict(schema=1, source=str(path.relative_to(ROOT)), legend=LEGEND, motions=list(records.values()),
                sequences=sequences, drills=[dict(id=i+1,name=name,start_s=round((i if i<6 else i-6)*2.4,1),
                    end_s=round((i+1 if i<6 else i-5)*2.4,1)) for i,name in enumerate(LAB)])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--check', action='store_true', help='Test without writing any files')
    p.add_argument('--source', type=Path, help='Alternative Markdown list inside the repository')
    args = p.parse_args()
    sources = [args.source.resolve()] if args.source else list(ROOT.glob('outputs/*/Rushyard-Animation-List.md'))
    check(len(sources)==1, 'Specify a single --source Markdown inventory')
    data = generate(sources[0])
    html = PAGE.replace('DATA_HERE', json.dumps(data, ensure_ascii=False, separators=(',', ':')).replace('<',r'\u003c'))
    outputs = {OUTPUT:json.dumps(data, ensure_ascii=False, indent=2)+'\n', VIEW:html}
    for path, content in outputs.items():
        if args.check:
            check(path.read_text() == content, f'Outdated {path}')
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(content)
    check(json.loads(VIEW.read_text().split('id="db">')[1].split('</script>')[0]) == json.loads(OUTPUT.read_text()), 'Viewer data mismatch')
    print(len(data['motions']), 'motions,', len(data['sequences']), 'sequences,',
          dict(Counter(r['status'] for r in data['motions'])))


PAGE = r"""<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Rushyard • Animation registry</title>
<style>
@font-face{font-family:Anton;src:url('../Unreal/Rushyard/Content/Data/Anton.ttf')}
@font-face{font-family:Barlow;src:url('../Unreal/Rushyard/Content/Data/Barlow.ttf')}
*{box-sizing:border-box}body{--navy:#0a121a;--lime:#baf836;--soft:#9db1c2;--edge:#293d4c;margin:auto;padding:24px clamp(16px,3vw,52px);background:var(--navy);color:#f6fbff;max-width:1600px;font:16px/1.4 Barlow,system-ui,sans-serif}
header,nav,.line{display:flex;gap:12px;align-items:center;flex-wrap:wrap;justify-content:space-between}header{padding-bottom:15px;border-bottom:1px solid var(--edge)}a{color:var(--lime);text-underline-offset:4px}a:hover{color:white}
nav{justify-content:start;gap:16px;font-size:15px}.logo,h1,h2,.number{font:normal 30px/1.15 Anton,Impact,sans-serif;text-transform:uppercase;margin:0}
.logo{font-size:24px;color:var(--lime)}small,output,label,.mono,dt{font:600 12px/1.4 ui-monospace,monospace;letter-spacing:.05em;color:var(--soft);text-transform:uppercase}
h1{font-size:clamp(38px,4vw,62px);margin:24px 0 18px}h2{font-size:32px;margin:12px 0}h1+.mono{margin-top:10px}
button,input,select{font:inherit;border:1px solid var(--edge);background:#121f2c;color:inherit;border-radius:6px;padding:10px 12px;cursor:pointer}
button:focus-visible,select:focus-visible,input:focus-visible,a:focus-visible{outline:2px solid var(--lime);outline-offset:2px}input{cursor:text}
button:hover{border-color:var(--lime)}.filters{display:grid;grid-template-columns:1.4fr 1fr .7fr .7fr 1.2fr auto;gap:10px;align-items:end;margin:17px 0}
label{display:block;min-width:0}input,select{width:100%;display:block;font:16px/1.2 Barlow,system-ui,sans-serif;color:white;margin-top:5px;min-height:44px}
#counts{display:flex;gap:8px;flex-wrap:wrap}.stat{display:flex;align-items:center;gap:10px;text-transform:capitalize;min-width:125px;flex:1;padding:12px 15px;font-size:17px}
.stat[aria-pressed=true],.play{background:var(--lime);color:#132009;border-color:var(--lime)}
.stat:hover{box-shadow:inset 0 0 0 1px var(--lime)}
#explanation{font-size:15px;color:#b8ccdc;margin:8px 0}#context{color:#cddcea;max-width:1080px;margin:10px 0}
main{display:grid;gap:18px;grid-template-columns:minmax(0,1.85fr) minmax(330px,1fr);align-items:start}
#list{border:1px solid var(--edge);background:#0d1925;border-radius:8px;max-height:max(425px,57vh);overflow-y:auto;scrollbar-color:#45596a #12202e}
.row{display:grid;grid-template-columns:56px 1.35fr 1fr 100px;gap:10px;width:100%;text-align:left;align-items:center;background:transparent;padding:13px 14px;border:0;border-bottom:1px solid #243749;border-radius:0}
.row:hover{background:#1d3243}.row[aria-pressed=true]{background:#233849;box-shadow:inset 4px 0 var(--lime)}.row:focus-visible{outline-offset:-2px}
.row .mono{color:#bcd0e3}.row em{font-style:normal;font-size:14px;color:#c4d1df}
.row b{line-height:1.2}.state{display:flex;align-items:center;gap:7px;font-size:14px;text-transform:capitalize}.state:before{content:'';width:8px;height:8px;border-radius:50%;background:var(--tone,#7991a9)}
.calibrated{--tone:var(--lime)}.authored{--tone:#5ad8fc}.scripted{--tone:#fdc567}
aside{background:#132332;border-radius:8px;border:1px solid #2c4356;padding:22px;border-top:3px solid var(--lime)}
dt{margin-top:14px;color:#91b0c9}dd{margin:4px 0}.pill{font-size:15px;color:#bad0df;margin-bottom:18px}dl{margin-bottom:12px}.play{display:inline-block;text-decoration:none;border-radius:4px;padding:9px 12px;margin-top:12px}.play:hover{color:#0b1721;background:white}
#meta a{display:block;color:#adcee6;font-size:14px;overflow-wrap:anywhere}#list p{padding:15px}#back{display:none}
@media(max-width:960px){.filters{grid-template-columns:1fr 1fr 1fr}.row{grid-template-columns:50px 1fr 95px}.row em{display:none}.number{font-size:24px}}
@media(max-width:740px){body{padding-top:15px}main{display:flex;flex-direction:column}#list,aside{width:100%}#list{max-height:41vh}.stat{min-width:95px;font-size:14px;gap:6px;padding:9px}.filters{grid-template-columns:1fr 1fr}header{gap:8px}nav{gap:12px;font-size:14px}.row{padding:12px;font-size:15px;gap:6px;grid-template-columns:43px 1fr 82px}.state{font-size:12px;gap:4px}#back{display:block}h1{font-size:34px;margin:17px 0 10px}#counts{gap:5px}small{font-size:11px}h2{font-size:27px}}
</style>
<header><div class="line"><span class="logo">Rushyard</span><small>AFD South / Motion lab</small></div>
<nav><a href="footwork.html">Footwork</a><a href="field-tests.html">Field tests</a><a href="sprint-benchmark.html">Accuracy</a><a href="../art/MotionLab/SprintReview.blend" download>Blender sprint</a><a href="../art/MotionLab/registry.json" download>JSON</a></nav></header>
<div class="line"><h1>Animation registry</h1><output id="total" aria-live="polite"></output></div>
<div id="counts" role="group" aria-label="Filter by support"></div>
<p id="explanation"></p>
<section class="filters" id="filters">
<label>Find movement<input id="search" type="search" placeholder="ID, cue or outcome"></label>
<label>Category<select id="category"></select></label>
<label>Priority<select id="priority"></select></label>
<label>Format<select id="format"></select></label>
<label>Play sequence<select id="sequence"></select></label>
<button id="reset">Reset</button>
</section>
<p id="context"></p>
<main><div id="list" role="group" aria-label="Motions"></div><aside id="info" aria-label="Selected animation" tabindex="-1">
<div class="line"><small id="code"></small><span id="status"></span></div>
<h2 id="name"></h2><div class="pill" id="tags"></div>
<dl><dt>What to watch</dt><dd id="cue"></dd><dt>Possible exit</dt><dd id="exit"></dd>
<dt>Current support</dt><dd id="evidence"></dd></dl>
<div id="meta"></div><div id="watch"></div>
<p><a id="back" href="#filters">Back to filters</a></p></aside></main>
<script type="application/json" id="db">DATA_HERE</script>
<script>
const $=id=>document.getElementById(id);
const {motions,legend,sequences,drills}=JSON.parse($('db').textContent);
const map=new Map(motions.map(m=>[m.id,m]));
const haystack=new Map(motions.map(m=>[m.id,[m.id,m.name,m.category,m.cue,m.exit,m.evidence].join(' ').toLowerCase()]));
let mode='all',selected=map.has(location.hash.slice(1))?location.hash.slice(1):'MV05';
function centerSelection(){
 const item=$('btn'+selected),list=$('list');
 if(item)list.scrollTop=Math.max(0,item.offsetTop-list.offsetTop-list.clientHeight*.25)
}
const pickers=['category','priority','format'];
for(const key of pickers){
 $(key).add(new Option('All '+({category:'categories',priority:'priorities',format:'formats'})[key],''));
 for(const x of new Set(motions.map(m=>m[key])))$(key).add(new Option(x,x));
}
$('sequence').add(new Option('All sequences',''));
sequences.forEach((s,i)=>$('sequence').add(new Option(s.name,String(i))));
function node(tag,txt,cls){
 const el=document.createElement(tag);el.textContent=txt;if(cls)el.className=cls;return el;
}
for(const key of ['all',...Object.keys(legend)]){
 const button=node('button','','stat');
 button.append(node('span',key==='all'?motions.length:motions.filter(m=>m.status===key).length,'number'),node('span',key));
 button.dataset.mode=key;
 button.onclick=()=>{mode=key;draw()};
 $('counts').append(button)
}
function details(m){
 const prev=$('list').querySelector('[aria-pressed=true]');
 if(prev)prev.setAttribute('aria-pressed','false');
 if(!m){$('info').hidden=true;return}
 $('info').hidden=false;selected=m.id;
 $('btn'+selected).setAttribute('aria-pressed','true');
 $('code').textContent=m.id+' / '+m.category;
 $('status').textContent=m.status;$('status').className='state '+m.status;
 for(const key of ['name','cue','exit'])$(key).textContent=m[key];
 $('tags').textContent=m.priority+' priority  ·  '+m.format;
 $('evidence').textContent=m.evidence||legend.planned;
 $('meta').replaceChildren();$('watch').replaceChildren();
 if(m.source){
  const link=node('a',m.source+'  /  '+m.symbol);
  link.href='../Unreal/Rushyard/Source/Rushyard/'+m.source;$('meta').append(link)
 }
 if(m.drill){
  const d=drills[m.drill-1],play=node('a','Watch drill '+d.id+'  ·  '+d.name,'play');
  play.href='screenshots/Pro/'+(d.id<=6?'MotionLab':'FieldTests')+'.mp4#t='+d.start_s+','+d.end_s;
  $('watch').append(play)
 }else if(m.status==='scripted'){
  const play=node('a','Watch fourth down','play');
  play.href='screenshots/Pro/FourthDown-Pace.mp4';$('watch').append(play)
 }
}
function draw(){
 for(const b of $('counts').children)b.setAttribute('aria-pressed',String(b.dataset.mode===mode));
 $('explanation').textContent=legend[mode]||'Counts describe animation requirements. Open a movement to check which parts are supported and which outcomes are proposed.';
 const seq=sequences[$('sequence').value];
 $('context').textContent=seq?'Decision point — '+seq.cue+'. '+seq.note:'';
 const terms=$('search').value.toLowerCase().trim().split(/\s+/);
 const base=seq?[...seq.before,...seq.after].map(id=>map.get(id)):motions;
 const subset=base.filter(m=>(mode==='all'||m.status===mode)&&pickers.every(k=>!$(k).value||$(k).value===m[k])&&terms.every(t=>haystack.get(m.id).includes(t)));
 $('total').textContent=subset.length+' of '+motions.length+' movements';
 const list=$('list');list.replaceChildren();
 const frag=document.createDocumentFragment();
 for(const m of subset){
  const b=node('button','','row');b.id='btn'+m.id;b.setAttribute('aria-pressed','false');
  b.append(node('span',m.id,'mono'),node('b',m.name),node('em',m.category),node('span',m.status,'state '+m.status));
  b.onclick=()=>{details(m);if(matchMedia('(max-width:740px)').matches)$('info').focus()};
  frag.append(b)
 }
 list.append(frag);
 if(!subset.length)list.append(node('p','No matching movements. Clear a filter or reset the list.'));
 const chosen=subset.find(m=>m.id===selected)||subset[0];
 details(chosen);
 centerSelection();
}
$('reset').onclick=()=>{for(const k of [...pickers,'sequence','search'])$(k).value='';mode='all';selected='MV05';draw()};
$('search').oninput=draw;
for(const k of [...pickers,'sequence'])$(k).onchange=draw;
draw();
document.fonts.ready.then(centerSelection);
window.addEventListener('resize',centerSelection);
</script>
</html>
"""

if __name__ == '__main__':
    main()
