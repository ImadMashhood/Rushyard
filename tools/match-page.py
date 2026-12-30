"""Build the mobile film and scouting page from the same roster and ratings as the game."""
from html import escape
from pathlib import Path
import re
import json

base=Path(__file__).resolve().parents[1]
docs=base/'docs'
source=base/'Unreal/Rushyard/Source/Rushyard'
clubs=json.loads((base/'league.json').read_text())['conferences'][0]['divisions'][2]['teams']
values=re.findall(r'\{([0-9,]+)\}, // (.*)',(source/'Ratings.h').read_text())
physical=re.findall(r'\{"[^"]+",\d+,([0-9.]+),([0-9.]+)\}',(source/'Rosters.h').read_text())
# This archive pairs South players with their original forty scouting reports.
physical=physical[:40]
values=values[:40]
assert len(physical)==40
rows=[line.strip('|').split('|') for line in (docs/'afd-south-ratings.md').read_text().splitlines() if line.startswith('|') and '](' in line]
assert len(rows)==len(values)==40
page="""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1"><title>Rushyard • AFD South</title>
<style>
*{box-sizing:border-box}body{background:#08101b;color:#f3f6fa;margin:0 auto;padding:16px;max-width:840px;font:16px/1.4 system-ui,sans-serif}header,nav,.line{display:flex;align-items:center;justify-content:space-between;gap:6px}header{margin:2px 0 18px;font-size:12px;font-weight:800;letter-spacing:.14em}header strong{font-size:20px;font-weight:1000;letter-spacing:-.05em;font-style:italic}header strong:before{content:'/// ';color:#befe39}video{display:block;width:100%;background:#03080c;aspect-ratio:16/9}h1,h2,h3{letter-spacing:-.045em;margin:15px 0 5px;line-height:1.2}h1{font-size:clamp(24px,6vw,38px)}p{color:#b4c2d2;margin:6px 0 18px;font-size:15px}b,strong,summary{color:white}a{color:#73d9ff}summary,button{cursor:pointer}details{padding:14px;background:#102030;border-left:3px solid #befe39;margin:8px 0 20px}summary{font-weight:750}details p{margin:10px 0 2px}nav{position:sticky;top:0;background:#08101b;padding:8px 0 12px}button{font:800 16px system-ui;color:#eef4fa;flex:1;min-height:46px;border:0;background:#1c2d3d}button[aria-pressed=true]{background:#befe39;color:#08101b}article{padding:16px 0 18px;border-top:1px solid #304352}h3{font-size:20px;margin:0;overflow-wrap:anywhere}small{color:#9aafc4}article a{font-size:13px}.line{margin:12px 0 6px}.line span{display:grid;flex:1;background:#142231;text-align:center;font-size:10px;text-transform:uppercase;padding:6px 0;color:#b3c7d6;font-weight:650}.line b{font-size:20px;font-variant-numeric:tabular-nums}.line .star{color:#befe39}
.line{display:grid;grid-template-columns:repeat(6,minmax(0,1fr));gap:4px}.line span{padding:6px 1px;font-size:10px}
@media(max-width:470px){.line{grid-template-columns:repeat(4,minmax(0,1fr))}}
</style>
<header><strong>RUSHYARD</strong> AFD SOUTH / 7 V 7</header>
<video controls playsinline preload="metadata" src="/match.mp4"></video>
<h1>Houston vs. Indianapolis</h1>
<p>Unreal Engine match highlights · Automated play, first to seven touchdowns · Silent replay</p>
<details><summary>How to play the ball</summary>
<p><b>C / right stick click</b> bumps a receiver within reach. Miss the jam and you give up a step.</p>
<p><b>Y</b> swats the pass. <b>X</b> tries for a pick. Let go of the stick for pursuit help or steer toward the catch point. A pick turns into a live return.</p>
<p><b>Tap X</b> when two bars appear. Win the catch, fight through a wrap or steal possession. The displayed rating determines how far one tap moves the bar. A held button counts once.</p>
<p><b>U / RB</b> opens the mixed draft from Kick Off. Pick a quarterback, six other starters and three reserves.</p></details>
<h2>Scouting reports</h2><p>40 players · Original ratings out of 99. Green scores are 90 and up. The linked football stats informed the original estimates. Move, QB grip, jump and hit are design choices for gameplay.</p>
<details open><summary>How ratings affect play</summary>
<p><b>Pass</b> sets passing speed from a planted stance. <b>Move</b> takes over as the QB rolls out. A lower grade adds more drift at release. <b>QB grip</b> protects the ball during a sack or scramble.</p>
<p><b>Speed</b> affects running pace in matches. <b>Power</b> is leverage in contact. <b>Jump</b> affects hurdle clearance, high grabs and aerial contests. <b>Hands</b> affects receiving. <b>Secure</b> protects a runner through contact.</p>
<p><b>Cover</b> helps break up or intercept passes. <b>Tackle</b> helps finish a wrap. <b>Hit</b> adds drive to a collision or diving tackle and makes strips more likely. Angle and relative speed still matter.</p></details>
<nav aria-label="Club">"""
for index,code in enumerate(['HOU','IND','JAX','TEN']):
    page+=f'<button aria-pressed="{str(index==0).lower()}">{code}</button>'
page+='</nav>'
for i,club in enumerate(clubs):
    page+='<section'+(' hidden' if i else '')+'><h2>'+escape(club['name'])+'</h2><p>Seven starters and three reserves</p>'
    for j,player in enumerate(club['players']):
        name,real,*stat,ref=rows[i*10+j]
        k=i*10+j
        grades=values[k][0].split(',')
        assert grades[:5]==stat and values[k][1]==name==player['alias'] and real==player['realName']
        pace,power=map(float,physical[k])
        stat=[int(pace*90+1e-5),int(power*78+1e-5),*grades]
        note,url=ref[1:-1].split('](')
        page+=f'<article><h3>{escape(name)}</h3><small>{escape(real)} · {escape(player["position"])}</small><div class="line">'
        for label,v in zip(['Speed','Power','Pass','Hands','Cover','Tackle','Secure','Move','QB grip','Jump','Hit'],stat):
            cls='star' if int(v)>=90 else ''
            page+=f'<span>{label}<b class="{cls}">{v}</b></span>'
        page+=f'</div><a href="{escape(url)}">{escape(note)} ↗</a></article>'
    page+='</section>'
page+="""<script>
const buttons=document.querySelectorAll('nav button'), teams=document.querySelectorAll('section');
buttons.forEach((b,i)=>b.onclick=()=>{
  const pinned=document.querySelector('nav').getBoundingClientRect().top<=1;
  buttons.forEach((el,j)=>{el.setAttribute('aria-pressed',String(i===j));teams[j].hidden=i!==j});
  if(pinned) window.scrollTo(0,teams[i].offsetTop-70);
});
if(location.protocol==='file:')document.querySelector('video').src='screenshots/Pro/South-Match.mp4';
</script></html>"""
(docs/'south-match.html').write_text(page)
