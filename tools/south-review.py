"""Make a portable uniform viewer from the twenty Unreal -YardKitCheck captures."""
import base64,json,re,subprocess,sys
from pathlib import Path

root=Path(__file__).resolve().parents[1]
source=Path(sys.argv[1])
roster=(root/'Unreal/Rushyard/Source/Rushyard/Rosters.h').read_text()
players=re.findall(r'\{"([^"]+)",(\d+),',roster)[:40]  # South only
assert len(players)==40
def embed(path):
    jpg=subprocess.check_output(['ffmpeg','-loglevel','error','-i',str(path),'-frames:v','1','-q:v','2','-f','mjpeg','pipe:1'])
    return 'data:image/jpeg;base64,'+base64.b64encode(jpg).decode()
images=[embed(source/f'South{i:02}.png') for i in range(20)]
page="""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Rushyard • South uniforms</title>
<style>
*{box-sizing:border-box}body{font-family:Arial,sans-serif;background:#090e17;color:#fcfaf3;margin:0}
main{max-width:1080px;margin:auto;padding:clamp(12px,4vw,42px)}
header,nav,section{display:flex;align-items:center;justify-content:space-between;gap:7px}
header{border-bottom:1px solid #363f4f;padding-bottom:18px;font-size:11px;font-weight:bold;letter-spacing:2px}
header b{font-size:19px;color:#baff3b;font-style:italic;letter-spacing:-1px}
h1{font-size:clamp(26px,5vw,55px);text-transform:uppercase;letter-spacing:-.04em;margin:24px 0 12px;line-height:1}
nav{margin-top:20px}nav button{flex:1}button{cursor:pointer;background:#1c2534;color:white;border:0;border-radius:4px;font-weight:700;padding:12px}
button[aria-pressed=true]{background:var(--ink);color:#0a1221}
section{margin:18px 0 12px}section label{color:#bac9d6;font-size:13px}
figure{margin:0 0 18px;background:#131c2a}img{display:block;width:100%;height:auto}figcaption{display:grid;grid-template-columns:repeat(5,1fr);padding:12px 0}
span{text-align:center;font-size:clamp(10px,1.6vw,16px);overflow-wrap:anywhere;padding:0 3px}
span b{display:block;color:var(--ink);margin-bottom:6px;font-size:1.1em}
details{border-top:1px solid #363f4f;padding:16px 0}summary{cursor:pointer;font-weight:bold}details img{margin-top:12px}a{display:block}
</style>
<main><header><b>/// RUSHYARD</b> AFD SOUTH &nbsp; / &nbsp; UNIFORMS</header>
<nav aria-label="Club"></nav><h1></h1>
<section><label>10 players &nbsp; / &nbsp; Home kit</label><div><button id="front">Front</button> <button id="back">Back</button></div></section>
<article></article><details><summary>Matchup preview</summary><img alt="Kickoff menu"></details></main>
<script>
const roster=PLAYERS,photos=IMAGES,clubs=['Houston Mexicans','Indianapolis Incests','Jacksonville Cougars','Tennessee Triggers'],colors=['#ffac42','#b4d7ff','#74edd6','#71ceff']
const el=s=>document.querySelector(s)
let team=0,back=false
for(const [i,abbr] of ['HOU','IND','JAX','TEN'].entries()){
const b=document.createElement('button');b.textContent=abbr;b.onclick=()=>{team=i;render()};el('nav').append(b)}
function render(){
el('main').style.setProperty('--ink',colors[team]);el('h1').textContent=clubs[team]
document.querySelectorAll('nav button').forEach((b,i)=>b.setAttribute('aria-pressed',team===i))
el('#front').setAttribute('aria-pressed',!back);el('#back').setAttribute('aria-pressed',back)
el('article').replaceChildren()
for(let row=0;row<2;row++){
const figure=document.createElement('figure'),image=document.createElement('img'),cap=document.createElement('figcaption')
image.src=photos[4+4*team+2*Number(back)+row];image.alt=clubs[team]+(back?' back':' front')
for(const [name,num] of roster.slice(team*10+row*5,team*10+row*5+5)){
const player=document.createElement('span'),tag=document.createElement('b')
tag.textContent='#'+num;player.append(tag,name);cap.append(player)}
figure.append(image,cap);el('article').append(figure)}
el('details img').src=photos[team]}
el('#front').onclick=()=>{back=false;render()};el('#back').onclick=()=>{back=true;render()};render()
</script></html>"""
(root/'docs/south-uniforms.html').write_text(page.replace('PLAYERS',json.dumps(players)).replace('IMAGES',json.dumps(images)))
