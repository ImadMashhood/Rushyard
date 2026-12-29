"""Rebuild the offline Unreal film viewer and independent Blender stride inspector."""
import argparse
import csv
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LAB = ROOT / "art/MotionLab"


def film_samples(source):
    """Map simulation steps to the 30 Hz captures without interpolating contact."""
    with (source / "UnrealFeet.csv").open(encoding="utf-8-sig") as f:
        rows = list(csv.DictReader(f))
    if len(rows) != 6 * 143:
        raise ValueError("Expected 143 Unreal steps per drill")
    frames = []
    fields = ["left_heel_cm", "left_toe_cm", "right_heel_cm", "right_toe_cm"]
    for i, row in enumerate(rows):
        drill, step = divmod(i, 143)
        if (int(row["drill"]), int(row["step"])) != (drill+1, step):
            raise ValueError(f"Missing or out of order Unreal step at row {i+2}")
        if step % 2 == 0:
            frames.append([float(row[k]) for k in fields])
    return frames


def load(source):
    with (LAB / "sprint.csv").open() as f:
        keys = list(csv.DictReader(f))
    with (source / "SprintFeet.csv").open() as f:
        feet = list(csv.DictReader(f))
    audit = json.loads((source / "SprintAudit.json").read_text())
    n = len(keys)
    if n != audit["samples"] or n % 2 or len(feet) != n * 2:
        raise ValueError("Inconsistent stride samples")
    samples = {side: [] for side in "AB"}
    for row in feet:
        side = row["side"]
        i = len(samples[side])
        phase = (i + (n//2 if side == "B" else 0)) % n
        if i+1 != int(row["frame"]) or abs(float(row["phase"])-float(keys[phase]["phase"])) > .0001:
            raise ValueError("Out of order Blender sample")
        sample = dict(heel=round(float(row["heel_z_cm"]), 5),
                      toe=round(min(float(row["big_toe_z_cm"]), float(row["small_toe_z_cm"])), 5),
                      pitch=round(float(keys[phase]["toe"]), 3))
        samples[side].append(sample)
    if len(samples['A']) != n or len(samples['B']) != n:
        raise ValueError("Incomplete foot pair")
    return dict(sides=list(samples.values()), seconds=audit["seconds"],
                stride=audit["stride_cm"], film=film_samples(source))


PAGE = """<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Rushyard • Footwork review</title>
<style>
@font-face{font-family:Anton;src:url(../Unreal/Rushyard/Content/Data/Anton.ttf)}
@font-face{font-family:Barlow;src:url(../Unreal/Rushyard/Content/Data/Barlow.ttf)}
*{box-sizing:border-box}
body{--left:#55dfff;--right:#bcfb39;--dim:#a0b7c9;--edge:#2a404f;--card:#11212e;background:#08111a;color:#f3f8fc;
font:16px/1.38 Barlow,system-ui,sans-serif;max-width:1840px;margin:auto;padding:20px clamp(14px,2.6vw,48px)}
header,.line,.controls,nav,footer{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px}
header{border-bottom:1px solid var(--edge);padding-bottom:14px}header nav{gap:20px}
a{color:var(--right);text-underline-offset:4px}a:hover{color:white}
b,h1,h2{font:normal 26px/1.2 Anton,Impact,sans-serif;text-transform:uppercase;margin:0}
b{color:var(--right)}h1{font-size:clamp(35px,3.2vw,54px);margin:18px 0}h2{font-size:30px;margin:4px 0 8px}
.micro,output,th{font:600 12px/1.35 ui-monospace,monospace;text-transform:uppercase;color:var(--dim);letter-spacing:.055em}
output{color:white;letter-spacing:.025em}p{margin:8px 0 12px;color:#c5d6e2}
main{display:grid;grid-template-columns:minmax(0,1.95fr) minmax(390px,1fr);gap:clamp(12px,1.7vw,28px);align-items:start}
video{width:100%;display:block;aspect-ratio:16/9;background:black;cursor:pointer;border-radius:6px 6px 0 0}
video:fullscreen{object-fit:contain}
.deck,aside{background:var(--card);border:1px solid var(--edge);border-radius:8px;overflow:hidden}
.deck{padding-bottom:13px}.controls{padding:0 14px}.line{gap:8px}
#live{display:grid;grid-template-columns:auto 1fr 1fr;align-items:center;gap:12px;padding:12px 14px;background:#0d1b26;border-bottom:1px solid var(--edge)}
#live div{display:flex;align-items:center;gap:6px;justify-content:space-evenly;border-left:1px solid var(--edge);padding-left:10px}
#live strong{font:600 16px ui-monospace,monospace;color:white;text-align:right;min-width:5ch}
#live .low{color:#ff796a}
button{border:1px solid #3a5366;border-radius:5px;background:#182e3e;color:white;font:600 14px/1.2 Barlow,system-ui;padding:10px 12px;cursor:pointer}
button:hover{border-color:var(--right)}button[aria-pressed=true],.play{background:var(--right);color:#0b1c11;border-color:var(--right)}
button:focus-visible,input:focus-visible,a:focus-visible{outline:2px solid var(--left);outline-offset:2px}
.play{min-width:70px}.icon{font:20px/1 monospace;height:39px;padding:5px 12px}
input{margin:9px 0;accent-color:var(--right);cursor:pointer;width:100%;min-height:24px;display:block}
#timeline{width:calc(100% - 28px);margin:6px 14px}
#drills{display:grid;grid-template-columns:repeat(6,1fr);gap:7px;margin:14px 0}
#drills button{text-align:left;padding:9px 10px;min-height:61px;font-size:15px}
#drills small{display:block;font:600 11px monospace;opacity:.73;margin-bottom:4px}
.watch{border-left:3px solid var(--left);padding:2px 15px;margin:18px 0 8px}
.watch p{margin:4px 0}#error{color:#ffb596;padding:8px 14px}
aside{padding:clamp(14px,1.5vw,24px)}aside p{font-size:15px}
#plot{display:block;width:100%;aspect-ratio:420/173;cursor:crosshair;touch-action:pan-y;margin-top:10px}
.left{color:var(--left)}.right{color:var(--right)}
table{border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums;margin:12px 0}
td,th{text-align:right;border-bottom:1px solid var(--edge);padding:6px 1px}
td:first-child,th:first-child{text-align:left}td:not(:first-child){font:14px ui-monospace,monospace}
td:nth-child(2),td:nth-child(3){width:24%}
.muted{font-size:14px;color:var(--dim)}.fine{margin:8px 0 0}
details{margin-top:12px;border-top:1px solid var(--edge);padding-top:10px}
summary{font-size:15px;cursor:pointer;color:#cedee9}
footer{margin-top:22px;border-top:1px solid var(--edge);padding:15px 0}
@media(max-width:1120px){main{grid-template-columns:minmax(0,1.65fr) minmax(350px,1fr)}#drills{grid-template-columns:repeat(3,1fr)}}
@media(max-width:900px){main{grid-template-columns:1fr}#drills{grid-template-columns:repeat(6,1fr)}#plot{max-height:260px}body{padding-top:14px}}
@media(max-width:700px),(min-width:901px) and (max-width:1140px){
#live{grid-template-columns:1fr 1fr;gap:7px;padding:9px 10px}
#live>span{grid-column:1/-1;text-align:center}
#live div{display:grid;grid-template-columns:1fr auto;padding:0 8px}
#live div:first-of-type{border:none}#live div span:first-child{grid-column:1/-1}}
@media(max-width:620px){#drills{grid-template-columns:repeat(3,1fr)}header nav{gap:13px}header nav a,footer a{font-size:14px}button{padding:9px 10px}
.controls{gap:8px;padding:0 10px}h1{margin:14px 0}.line{gap:6px}#drills button{font-size:14px;padding:8px;min-height:56px}td{font-size:14px}}
</style>
<header><div class="line"><b>Rushyard</b><span class="micro">AFD South / Motion lab</span></div>
<nav><a href="field-tests.html">Drills 7–18</a><a href="sprint-benchmark.html">Sprint accuracy</a><a href="motion-registry.html">Animation registry</a><a href="screenshots/Pro/MotionLab.mp4">Open film</a></nav></header>
<div class="line"><h1>Footwork review</h1><span class="micro">Unreal Engine &nbsp; / &nbsp; Six drills &nbsp; / &nbsp; 30 fps</span></div>
<main>
<section aria-label="Unreal drill footage">
<div class="deck">
<video id="film" playsinline muted preload="auto" aria-label="Six animated football drills"></video>
<div id="error" hidden>Open this page from the project with MotionLab.mp4 in docs/screenshots/Pro.</div>
<div id="live" class="micro" role="group" aria-label="Focused player’s heel and toe clearances in centimeters">
<span>Unreal · cm</span>
<div><span class="left">Left</span><span>Heel</span><strong></strong><span>Toe</span><strong></strong></div>
<div><span class="right">Right</span><span>Heel</span><strong></strong><span>Toe</span><strong></strong></div>
</div>
<input id="timeline" type="range" min="0" max="431" value="0" aria-label="Film frame">
<div class="controls">
<div class="line"><button id="play" class="play">Play</button><button id="prev" class="icon" aria-label="Previous frame">←</button>
<button id="next" class="icon" aria-label="Next frame">→</button><output id="time"></output></div>
<div class="line" id="speed"><button data-rate=".25">¼×</button><button data-rate=".5">½×</button>
<button data-rate="1" aria-pressed="true">1×</button><button id="loop" aria-pressed="false">Loop drill</button></div>
</div></div>
<nav id="drills" aria-label="Jump to drill"></nav>
<div class="line"><span class="micro" id="phase"></span><button id="bones">Jump to skeleton</button></div>
<div class="watch"><span class="micro">Watch the feet</span><p id="cue"></p></div>
<p class="muted">The strip under the film tracks the featured player’s heel and toe probes. Heights more than 1 cm below turf appear in red. Each frame advances two simulation steps. <a href="../art/MotionLab/UnrealFeet.csv">All Unreal samples</a></p>
<p class="muted">Press 1–6 to select a drill, Space to play or pause, and the arrow keys to step. B jumps to the skeleton.</p>
</section>
<aside aria-label="Independent Blender sprint cycle">
<div class="line"><span class="micro">Blender / Independent replay</span><output id="sample"></output></div>
<h2>Sprint cycle</h2>
<p>This panel follows one steady stride on the Blender mesh. Its clock runs separately from the six drills.</p>
<div class="line"><span class="micro">Clearance · cm</span><span class="line micro"><span class="left">Left</span><span class="right">Right</span></span></div>
<svg id="plot" viewBox="0 0 420 173" preserveAspectRatio="none" role="img" aria-label="Heel and toe clearance over a stride for each foot, with contact bars below"></svg>
<div class="line micro"><span>━━ Heel &nbsp; ┄┄ Toe</span><span>Bars show contact</span></div>
<input type="range" id="stride" min="0" value="0" aria-label="Blender sample">
<div class="line"><div class="line"><button id="cycle">Play stride</button><button id="back" class="icon" aria-label="Previous sample">←</button>
<button id="forward" class="icon" aria-label="Next sample">→</button></div><span id="scale" class="micro"></span></div>
<table><thead><tr><th>Measurement</th><th class="left">Left</th><th class="right">Right</th></tr></thead><tbody id="readout"></tbody></table>
<p id="stats" class="muted fine"></p>
<details><summary>How to read these checks</summary>
<p>The colored strips mark samples when the heel or toe comes within 1 cm of the turf. Heel height uses the lowest point in the rear 35% of the sole. Toe height uses the lower of the two front zones. A negative height means the mesh crossed below turf.</p>
<p>Toe pitch is a target from the fitted stride curve. Foot landmarks in the source footage are 2D estimates. Occlusion and changing camera angles can affect them. The mesh checks describe this one sprint cycle only.</p></details>
</aside>
</main>
<footer><span class="micro">Stride files</span><nav><a href="../art/MotionLab/SprintReview.blend" download>Blender scene</a>
<a href="../art/MotionLab/SprintFeet.csv">Foot samples</a><a href="../art/MotionLab/sprint.csv">Motion curve</a>
<a href="../art/MotionLab/SprintAudit.json">Audit</a></nav></footer>
<script>
const $=id=>document.getElementById(id), video=$('film'), fps=30, drillLength=72;
const data=__INPUT__, probes=document.querySelectorAll('#live strong');
const names=['Sprint','Cutback','Pass release','Reception','Wall vault','Pursuit'];
const cues=[
 'Follow the planted shoe past the hips. Look for sliding, then check how the heel recovers before the next landing.',
 'Watch the runner load the outside foot and rotate the hips. The shoe should release before the body accelerates away.',
 'Check whether the lead foot plants before the shoulders unwind and the throwing hand releases the ball.',
 'Follow the receiver’s stride as the shoulders turn toward the ball. Check whether the next plant matches the new direction.',
 'Look for the foot touching the wall before push-off, then check the first landing step back on the field.',
 'Watch the last two steps before contact. Check whether either player’s cleats slide or cross the ground during the fall.'
];
let frame=0, loop=false, target=0, active=-1;
const pad=n=>String(n).padStart(3,'0');
const jumps=names.map((name,i)=>{
 const btn=document.createElement('button');
 btn.innerHTML='<small>0'+(i+1)+'</small>'+name;
 btn.onclick=()=>seek(i*drillLength);
 $('drills').append(btn);
 return btn;
});
function display(n){
 frame=Math.min(431,Math.max(0,n));
 $('timeline').value=frame;
 $('time').textContent='F '+pad(frame)+' / 431';
 data.film[frame].forEach((height,i)=>{
   probes[i].textContent=height.toFixed(1);
   probes[i].classList.toggle('low',height < -1);
 });
 const slot=Math.floor(frame/drillLength), local=frame%drillLength;
 $('phase').textContent=names[slot]+'  /  Step '+pad(local*2)+'  /  '+(local>=18&&local<=54?'Skeleton':'Clean view');
 if(active!==slot){
   active=slot;
   jumps.forEach((b,i)=>b.setAttribute('aria-pressed',i===slot));
   $('cue').textContent=cues[slot];
 }
}
// Keep the latest target during a scrub. Overlapping seeks can stall H.264 decoding.
let queued=null;
function flush(){
 if(queued===null||video.seeking||!video.readyState)return;
 video.currentTime=(queued+.25)/fps;
 queued=null;
}
video.onseeked=flush;
function seek(n,pause=true){
 if(pause)video.pause();
 display(n);
 target=active;
 queued=frame;
 flush();
}
function toggle(){if(video.paused){if(video.ended)seek(0); video.play().catch(()=>{});}else video.pause()}
video.onplay=()=>{$('play').textContent='Pause'};
video.onpause=()=>{$('play').textContent='Play'};
video.onended=()=>{if(loop){seek(target*drillLength);toggle()}else display(431)};
video.onerror=()=>{$('error').hidden=false};
video.src='screenshots/Pro/MotionLab.mp4';
video.onloadedmetadata=()=>seek(29);
// Follow the presented frame when available, including at reduced playback rates.
function tick(now,info){
 if(!video.paused&&!video.seeking){
  const n=info?Math.round(info.mediaTime*fps):Math.floor(video.currentTime*fps+.0001);
  if(loop&&n>=(target+1)*drillLength)seek(target*drillLength,false);
  else if(frame!==n)display(n);
 }
 if(video.requestVideoFrameCallback)video.requestVideoFrameCallback(tick);
 else requestAnimationFrame(tick);
}
$('timeline').oninput=e=>seek(+e.target.value);
$('play').onclick=video.onclick=toggle;
$('prev').onclick=()=>seek(frame-1);
$('next').onclick=()=>seek(frame+1);
$('bones').onclick=()=>seek(active*drillLength+18);
$('loop').onclick=e=>{loop=!loop;target=active;e.target.setAttribute('aria-pressed',loop)};
const rates=[...document.querySelectorAll('[data-rate]')];
rates.forEach(b=>b.onclick=()=>{video.playbackRate=+b.dataset.rate;rates.forEach(r=>r.setAttribute('aria-pressed',r===b))});
display(0);tick();

const [L,R]=data.sides, N=L.length;
const xmin=31,xmax=411, X=i=>xmin+(xmax-xmin)*i/(N-1);
const ymax=20*Math.ceil(Math.max(...L.concat(R).map(p=>Math.max(p.heel,p.toe)))/20);
const Y=h=>110-h*100/ymax;
let svg='';
for(let h=0;h<=ymax;h+=20)svg+='<path stroke="#334b5e" d="M31 '+Y(h)+'H411"/><text x="23" y="'+(Y(h)+4)+'" fill="#adc0ce" text-anchor="end" font-size="12">'+h+'</text>';
for(const [k,series] of data.sides.entries()){
 const color=k?'#bcfb39':'#55dfff', y=127+k*22;
 for(const part of ['heel','toe']){
   const dash=part==='heel'?'none':'5 4';
   svg+='<polyline stroke="'+color+'" stroke-width="2" stroke-dasharray="'+dash+'" fill="none" points="'+series.map((p,i)=>X(i)+','+Y(p[part])).join(' ')+'"/>';
   svg+='<circle id="'+part+k+'" r="4" fill="'+(part==='heel'?color:'#08111a')+'" stroke-width="2" stroke="'+color+'"/>';
 }
 svg+='<text x="22" y="'+(y+10)+'" fill="'+color+'" text-anchor="end" font-size="13">'+(k?'R':'L')+'</text>';
 series.forEach((p,i)=>svg+='<rect x="'+(X(i)-3.1)+'" y="'+y+'" width="6.2" height="12" rx="1" fill="'+(Math.min(p.heel,p.toe)<=1?color:'#2b4152')+'"/>');
}
svg+='<path id="hair" stroke="#fff" stroke-dasharray="3 3" opacity=".74"/>';
$('plot').innerHTML=svg;
$('stride').max=N-1;
$('scale').textContent=Math.round(data.seconds*1000)+' ms / ⅛ speed';
let index=0,playing=false,epoch=0;
function sample(i){
 index=(i+N)%N;
 $('sample').textContent='Sample '+(index+1)+' / '+N;
 $('stride').value=index;
 const points=[L[index],R[index]];
 points.forEach((p,k)=>{for(const part of ['heel','toe']){
   const d=$(part+k);d.setAttribute('cx',X(index));d.setAttribute('cy',Y(p[part]))
 }});
 $('hair').setAttribute('d','M'+X(index)+' 5V167');
 const metrics=[['Contact',p=>p.heel<=1?(p.toe<=1?'Both':'Heel'):(p.toe<=1?'Toe':'Air')],
 ['Heel height · cm',p=>p.heel.toFixed(2)],['Toe height · cm',p=>p.toe.toFixed(2)],
 ['Toe pitch',p=>p.pitch.toFixed(1)+'°']];
 $('readout').innerHTML=metrics.map(([name,fn])=>'<tr><td>'+name+'</td><td>'+fn(points[0])+'</td><td>'+fn(points[1])+'</td></tr>').join('');
}
function manual(n){playing=false;$('cycle').textContent='Play stride';sample(n)}
function advance(t){
 if(!playing)return;
 const i=Math.floor(Math.max(0,t-epoch)*N/(8000*data.seconds))%N;
 if(i!==index)sample(i);
 requestAnimationFrame(advance);
}
$('cycle').onclick=()=>{
 if(playing){manual(index);return}
 playing=true;$('cycle').textContent='Pause stride';
 epoch=performance.now()-index*8000*data.seconds/N;
 requestAnimationFrame(advance);
};
$('back').onclick=()=>manual(index-1);
$('forward').onclick=()=>manual(index+1);
$('stride').oninput=e=>manual(+e.target.value);
function pick(e){
 const rect=$('plot').getBoundingClientRect();
 const t=((e.clientX-rect.left)*420/rect.width-xmin)/(xmax-xmin);
 manual(Math.round(Math.max(0,Math.min(1,t))*(N-1)));
}
$('plot').onpointerdown=e=>{$('plot').setPointerCapture(e.pointerId);pick(e)};
$('plot').onpointermove=e=>{if($('plot').hasPointerCapture(e.pointerId))pick(e)};
const both=L.concat(R);
$('stats').textContent='Stride length '+(data.stride/100).toFixed(2)+' m. Minimum clearance was '+
 Math.min(...both.map(p=>10*p.heel)).toFixed(2)+' mm at the heel and '+Math.min(...both.map(p=>10*p.toe)).toFixed(2)+' mm at the toe.';
sample(0);
document.addEventListener('keydown',e=>{
 if(e.altKey||e.metaKey||e.ctrlKey)return;
 if(e.key==='ArrowLeft'||e.key==='ArrowRight'){
   e.preventDefault();const d=e.key==='ArrowLeft'?-1:1;
   if(e.target.closest('aside'))manual(index+d);else seek(frame+d);
 }else if(e.code==='Space'&&!e.target.closest('aside')){
   e.preventDefault();if(!e.repeat)toggle();
 }else if(e.key.toLowerCase()==='b')$('bones').click();
 else if(/^[1-6]$/.test(e.key))jumps[+e.key-1].click();
});
</script>
</html>
"""


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--audit", type=Path, default=LAB)
    cli.add_argument("--out", type=Path, default=ROOT / "docs/footwork.html")
    args = cli.parse_args()
    payload = json.dumps(load(args.audit), separators=(",", ":"), allow_nan=False)
    args.out.write_text(PAGE.replace("__INPUT__", payload), encoding="utf-8")
