"""Build an offline window on the sprint benchmark. No streaming or page dependencies."""
import csv
from pathlib import Path
import json

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT/'art/MotionLab/Benchmark'


def load(path):
    with (path/'projection.csv').open() as f:
        proj = list(csv.DictReader(f))
    report = json.loads((path/'result.json').read_text())
    frames=[]
    for i in range(report['steps']):
        group=proj[i*16:(i+1)*16]
        if len(group)!=16 or any(int(r['step'])!=48+i for r in group):
            raise ValueError('Step order mismatch')
        frames.append([[float(r[k]) for k in ('engine_x','engine_z','reference_x','reference_z','distance')]
                       for r in group])
    return dict(frames=frames, report=report)


def write():
    payload = json.dumps([load(SOURCE),load(SOURCE/'Baseline')],separators=(',',':'),allow_nan=False)
    (ROOT/'docs/sprint-benchmark.html').write_text(PAGE.replace('__DATA__',payload))


PAGE = """<!doctype html>
<html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Rushyard · Sprint benchmark</title>
<style>
@font-face{font-family:Anton;src:url(../Unreal/Rushyard/Content/Data/Anton.ttf)}
@font-face{font-family:Barlow;src:url(../Unreal/Rushyard/Content/Data/Barlow.ttf)}
*{box-sizing:border-box}
body{--lime:#bcfb39;--cyan:#55dfff;--miss:#ff9366;--muted:#b2c6d5;--line:#2a404f;background:#08111a;color:#f3f8fc;
font:17px/1.4 Barlow,system-ui,sans-serif;max-width:1540px;margin:auto;padding:16px clamp(14px,3vw,46px)}
.flex,header,nav{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px}
header{padding-bottom:12px;border-bottom:1px solid var(--line)}a{color:var(--lime);text-underline-offset:4px}
h1,h2,b{font:normal 30px/1.2 Anton,Impact,sans-serif;text-transform:uppercase;margin:0}
h1{font-size:clamp(34px,4vw,54px);margin:16px 0}b{font-size:24px;color:var(--lime)}
nav{gap:16px}main{display:grid;grid-template-columns:minmax(420px,1.2fr) minmax(410px,1fr);gap:18px}
article,aside{background:#11212e;padding:18px;border:1px solid var(--line);border-radius:8px}
button,select{cursor:pointer;background:#1a303e;color:#f3f8fc;font:16px Barlow,sans-serif;
border-radius:5px;padding:9px 14px;border:1px solid #3d5666}button:hover,select:hover{border-color:var(--lime)}
.micro,output,td,th{font:600 13px/1.3 ui-monospace,monospace;text-transform:uppercase;font-variant-numeric:tabular-nums}
.micro,p,th{color:var(--muted)}
p{margin:10px 0 12px}small{font-size:15px}
strong{font:normal 36px/1 Anton,Impact,sans-serif}
.meters{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.meters>div{border-bottom:1px solid var(--line);padding:8px 0 14px}
.meters span{display:block;margin-bottom:8px}
#pose{width:100%;height:clamp(300px,47vh,550px);display:block;background:#091620;border-radius:5px;margin:12px auto}
#slide{width:100%;accent-color:var(--lime)}
table{border-collapse:collapse;width:100%;margin-top:8px}td,th{border-bottom:1px solid var(--line);text-align:right;padding:8px 2px}
td:first-child,th:first-child{text-align:left}
td:nth-child(2),td:nth-child(3){width:17%}
td:last-child{width:39%}
.bar{background:#254253;width:46%;height:7px;display:inline-block;margin-right:10px;border-radius:4px;overflow:hidden}
.bar i{height:100%;display:block;background:var(--cyan)}.fail{color:var(--miss)}
footer{margin-top:18px}details{color:var(--muted)}summary{cursor:pointer;color:white}
@media(max-width:905px){main{grid-template-columns:1fr}#pose{height:390px}}
@media(max-width:510px){article,aside{padding:10px}.bar{display:none}td:last-child{width:25%}strong{font-size:27px}td,th,.micro{font-size:11px}button{padding:8px 9px}#pose{height:315px}}
</style>
<header><div class="flex"><b>Rushyard</b><span class="micro">AFD South / Motion lab</span></div>
<nav><a href="footwork.html">Footwork review</a><a href="motion-registry.html">Animation registry</a></nav></header>
<div class="flex"><h1>Sprint benchmark</h1><select aria-label="Capture" id="trial"><option>Current build</option><option>Initial capture</option></select></div>
<main><article>
<div class="flex"><span class="micro">Side projection</span><span class="micro" style="color:var(--lime)">━━ Unreal</span>
<span class="micro" style="color:var(--cyan)">┄┄ Film median</span><span class="micro fail">● Outside tolerance</span></div>
<svg id="pose" viewBox="0 0 490 460" role="img" aria-label="Sprinting skeleton and measured median overlaid at the pelvis"></svg>
<input type="range" id="slide" aria-label="Simulation step" min="48" max="142" value="57">
<div class="flex"><div class="flex"><button id="back" aria-label="Previous step">←</button><output id="step"></output><button id="next" aria-label="Next step">→</button></div>
<button id="worst">Largest error</button><button id="side">Both sides</button></div>
<p id="cue"></p><small>Each arrow moves one 60 Hz simulation step. Cycle through both sides, left and right to separate overlapping limbs.</small>
</article>
<aside>
<div class="meters"><div><span class="micro">Passing steps</span><strong id="passed"></strong></div>
<div><span class="micro">Step rate</span><strong id="rate"></strong></div><div><span class="micro">Landmarks</span><strong id="joint"></strong></div></div>
<p id="description"></p>
<table><thead><tr><th>Distance</th><th>Left</th><th>Right</th><th>In range</th></tr></thead><tbody id="values"></tbody></table>
<p><small>Left and right show the current error as a percentage of torso length. The bars count all on-target points across both sides and all 95 steps.</small></p>
<p id="observations"></p>
</aside></main>
<footer><details><summary>How these scores were measured</summary>
<p>The 36 earlier shots supplied the fitted stride. Ten later shots from the same source formed the comparison. An earlier version used all 46 shots, so this retrospective check cannot establish independent performance. Both sides contribute to one median pose by stride phase. The camera view is approximated by projecting the world coordinates onto the field length and height axes.</p>
<p>Each shot uses its median shoulder-to-hip distance for scale. The hip midpoint is the origin for each frame. Separate left and right landmarks are still scored. Monocular footage, foot occlusion and the difference between anatomical toes and cleat tips limit precision. This measures sprint shape after phase alignment. It does not test tackle accuracy, depth or full-speed timing.</p>
<p id="details"></p></details>
<nav><a href="../art/MotionLab/Benchmark/result.json">Current results</a>
<a href="../art/MotionLab/Benchmark/step_errors.csv">Step errors</a><a href="../art/MotionLab/Benchmark/holdout.csv">Source shots</a>
<a href="../art/MotionLab/Benchmark/projection.csv">Coordinates</a></nav></footer>
<script>
const runs=__DATA__, $=id=>document.getElementById(id), pct=v=>(v*100).toFixed(1)+'%';
let side=0;
function render(){
 const {report:r,frames} = runs[$('trial').selectedIndex], names=Object.keys(r.joints);
 const n=+$('slide').value, frame=frames[n-48], fit=(v)=>v[4]<=r.tolerance, labels=['Both sides','Left side','Right side'];
 $('step').textContent='STEP '+n+' / 142';$('side').textContent=labels[side];
 $('passed').textContent=r.frames_pass+' / '+r.steps;
 $('rate').textContent=pct(r.frame_rate);$('joint').textContent=pct(r.pck20);
 $('description').textContent='The target is 95% of steps. A step passes only when all 16 landmarks fall within 20% of torso length of the film median.';
 const color=['#bcfb39','#55dfff'], line=(a,b,c,w,d='')=>'<line x1="'+a[0]+'" y1="'+a[1]+'" x2="'+b[0]+'" y2="'+b[1]+'" stroke="'+c+'" stroke-width="'+w+'" '+d+'/>';
 let svg='';
 for(let k=0;k<490;k+=57)svg+=line([k,0],[k,460],'#162c3a',1);
 for(let k=0;k<460;k+=57)svg+=line([0,k],[490,k],'#162c3a',1);
 const pos=(j,t)=>[245+frame[j][t*2]*114,177-frame[j][t*2+1]*114];
 for(const k of [1,0]){
   if(side && side!==k+1)continue;
   svg+='<g opacity="'+(side||k===0?1:.68)+'">';
   for(const t of [1,0]){
      for(const [a,b] of [[0,1],[1,2],[0,3],[3,4],[4,5],[5,6],[6,7],[5,7]]){
        svg+=line(pos(a*2+k,t),pos(b*2+k,t),color[t],t?3:5,t?'stroke-dasharray="5 4"':'');
      }
      for(let j=k;j<16;j+=2){
        const [x,y]=pos(j,t),c=(!t&&!fit(frame[j]))?'#ff9366':color[t];
        if(!t&&!fit(frame[j]))svg+=line(pos(j,t),pos(j,1),'#ff9366',1.6);
        svg+='<circle cx="'+x+'" cy="'+y+'" r="5" fill="'+(t?'#091620':c)+'" stroke="'+c+'" stroke-width="2"><title>'+labels[k+1]+' '+names[Math.floor(j/2)]+'</title></circle>';
      }
   }svg+='</g>';
 }
 $('pose').innerHTML=svg;
 $('values').innerHTML=names.map((name,i)=>{
   const v=r.joints[name].pck20;
   return '<tr><td>'+name+'</td>'+frame.slice(i*2,i*2+2).map(a=>'<td class="'+(fit(a)?'':'fail')+'">'+pct(a[4])+'</td>').join('')+
     '<td><span class="bar"><i style="width:'+pct(v)+'"></i></span>'+pct(v)+'</td></tr>';
 }).join('');
 const which=Array.from(frame.keys()).filter(i=>!side||i%2===side-1);
 const worst=which.reduce((a,b)=>frame[a][4]>frame[b][4]?a:b);
 $('cue').textContent=which.filter(i=>fit(frame[i])).length+' / '+which.length+' in range. Largest gap at the '+(worst%2?'right ':'left ')+names[Math.floor(worst/2)]+' ('+pct(frame[worst][4])+').';
 $('observations').textContent='Against individual film measurements, '+pct(r.individual.pck20)+' of valid points passed. '+r.individual.complete_frames_pass+' of '+r.individual.frames_with_all_16+' fully observed source frames passed.';
 const c=r.coverage;
 $('details').textContent=c.measured_frames+' of '+c.total_frames+' source frames contributed '+c.leg_cycles+' accepted leg cycles. The median cycle lasted '+Math.round(c.median_stride_seconds*1000)+' ms in the footage and '+Math.round(r.unreal_stride_seconds*1000)+' ms in Unreal.';
 $('worst').onclick=()=>{const err=frames.map(row=>Math.max(...which.map(j=>row[j][4])));$('slide').value=48+err.indexOf(Math.max(...err));render()};
}
$('slide').oninput=$('trial').onchange=render;
$('next').onclick=()=>{$('slide').stepUp();render()};
$('back').onclick=()=>{$('slide').stepDown();render()};
$('side').onclick=()=>{side=(side+1)%3;render()};
render();
</script></html>
"""

if __name__=='__main__':
    write()
