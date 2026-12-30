// Assemble the offline roster viewer and render its 16-QB print layout.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {pathToFileURL} = require('node:url');
const {chromium} = require('playwright-core');
const root = path.resolve(__dirname,'..');
const out = path.join(root,'outputs/Rushyard Caricatures');
const content = path.join(root,'Unreal/Rushyard/Content');
const source = path.join(content,'League/Caricatures');
const players = JSON.parse(fs.readFileSync(path.join(source,'players.json')));
// Keep the base gallery reproducible. Never include private art notes in the export.
if(process.argv.includes('--saved-names')){
  const edits=JSON.parse(fs.readFileSync(path.join(root,'outputs/Roster edits.json'),'utf8'));
  for(const p of players) if(edits[p.id]) p.name=edits[p.id].name;
}
const codes = [...new Set(players.map(p=>p.code))];
assert.equal(players.length,160);
assert.equal(players.filter(p=>p.position==='QB').length,16);
const cities = ['Houston','Indianapolis','Jacksonville','Tennessee','Buffalo','Miami','New England','New York','Baltimore','Cincinnati','Cleveland','Pittsburgh','Denver','Kansas City','Las Vegas','Los Angeles'];
const art = path.join(out,'art');
fs.mkdirSync(art,{recursive:true});
for(const code of codes)fs.copyFileSync(path.join(source,code+'.png'),path.join(art,code+'.png'));
for(const name of ['Anton.ttf','Barlow.ttf','Anton-LICENSE.txt','Barlow-LICENSE.txt'])
  fs.copyFileSync(path.join(content,'Data',name),path.join(art,name));
const html = `<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Rushyard • Player gallery</title>
<style>
@font-face{font-family:Anton;src:url(art/Anton.ttf)}@font-face{font-family:Barlow;src:url(art/Barlow.ttf)}
*{box-sizing:border-box}body{margin:0;color:#fcfaf1;background:#080e17;font:16px Barlow,sans-serif;--lime:#d8ff44}
main{width:min(100%,1296px);margin:auto;padding:34px 4% 45px}
header,.mark,.tools{display:flex;align-items:center;gap:10px}
header{justify-content:space-between;border-bottom:2px solid #647081;padding-bottom:17px;margin-bottom:22px}
.mark{font:23px Anton;letter-spacing:.04em}
.mark b{margin-left:6px;transform:skew(-19deg);width:34px;height:23px;background:repeating-linear-gradient(90deg,var(--lime) 0 8px, transparent 8px 13px)}
h1,.name{text-transform:uppercase;font-family:Anton;font-weight:400;line-height:1.16}
h1{font-size:clamp(38px,6vw,72px);margin:0 0 22px}header small{font:bold 14px Barlow;letter-spacing:.17em;color:var(--lime)}
.tools{flex-wrap:wrap;margin-bottom:26px}
button,select,input{border:1px solid #344153;background-color:#141f2c;color:white;font:17px Barlow;border-radius:5px;padding:11px 16px;max-width:100%}
button,select{cursor:pointer}button.active{color:#090f1a;background:var(--lime);border-color:var(--lime)}input{flex:1;min-width:145px}
#grid{display:grid;grid-template-columns:repeat(4,1fr);gap:22px 15px}
article{container-type:inline-size;position:relative;min-width:0;text-align:center;background:#172231;overflow:hidden;border-bottom:3px solid var(--team)}
.art{position:relative;isolation:isolate;overflow:hidden;height:86cqw;background:linear-gradient(125deg,#132031 20%,#243247)}
.art:before{content:"";position:absolute;inset:0;background:linear-gradient(140deg,#ffffff25,transparent 60%),var(--team);clip-path:polygon(23% 0,100% 0,100% 100%,0% 100%)}
.art:after{content:"";z-index:-1;position:absolute;inset:0;background:repeating-linear-gradient(-30deg,transparent 0 3px,#050c151a 3px 4px)}
.num{position:absolute;top:1.8cqw;left:2.4cqw;font:7.4cqw Anton;color:white}
.num span{font-size:4.6cqw;color:#acbdcb;margin-right:.5cqw}
.stripe{position:absolute;right:-8%;height:55%;width:136%;bottom:-27%;transform:rotate(-16deg);background:#0c1421;border-top:1.8cqw solid var(--trim);box-shadow:0 -1.4cqw #0c1421,0 -2.15cqw var(--trim)}
.face{position:absolute;bottom:0;left:50%;transform:translateX(-50%);overflow:hidden}
.face img{max-width:none;position:absolute;display:block}
.name{height:15cqw;display:flex;align-items:center;justify-content:center;white-space:nowrap;font-size:var(--size);letter-spacing:.005em;padding-top:2cqw}
.team{text-transform:uppercase;font:bold 5cqw Barlow;color:#cbdaea;letter-spacing:.13em;padding:1cqw 0 5cqw}
.team strong{color:var(--lime)}
#empty{padding:42px 0;text-align:center}
@media(max-width:850px){#grid{grid-template-columns:repeat(3,1fr)}}@media(max-width:600px){#grid{grid-template-columns:repeat(2,1fr);gap:14px 9px}main{padding-top:20px}.mark{font-size:18px}header small{font-size:11px}.tools>*{font-size:15px;padding:10px}}
body.print main{width:1248px;padding:34px 42px 42px}
.print .tools{display:none}.print header{border:none;margin:0;padding:0 0 12px}.print h1{display:flex;align-items:center;gap:24px;font-size:74px;line-height:1.25;margin:0 0 22px}.print h1:after{content:"";flex:1;height:22px;background:repeating-linear-gradient(110deg,#354152 0 4px,transparent 4px 10px)}
</style>
<main>
<header><div class="mark"><b></b>RUSHYARD</div><small id="count"></small></header>
<h1>Quarterbacks</h1>
<div class="tools"><button id="all">All players</button><button id="qb" class="active">Quarterbacks</button><select id="club" aria-label="Team"><option value="">All teams</option></select><input id="search" type="search" placeholder="Find a player" aria-label="Find a player"></div>
<section id="grid"></section><div id="empty" hidden>No matching players.</div></main>
<script>
const players=${JSON.stringify(players).replaceAll('<','\\u003c')},cities=${JSON.stringify(cities)};
const $=s=>document.querySelector(s);
const club=$('#club'),search=$('#search'),all=$('#all'),qb=$('#qb'),grid=$('#grid');
const poster=location.hash==='#print';
let onlyQB=poster||location.hash==='#qb';
if(poster)document.body.classList.add('print');
for(const p of players.filter(p=>p.position==='QB'))club.add(new Option(p.club,p.code));
function draw(){
 const selected=players.filter(p=>(!onlyQB||p.position==='QB')&&(!club.value||p.code===club.value)&&p.name.toLowerCase().includes(search.value.toLowerCase().trim()));
 all.classList.toggle('active',!onlyQB);qb.classList.toggle('active',onlyQB);
 $('#count').textContent=poster?'AFD   /   16 CLUBS':selected.length+' OF '+players.length+' PLAYERS';
 $('h1').textContent=onlyQB?'Quarterbacks':'Player gallery';
 $('#empty').hidden=selected.length!==0;grid.replaceChildren();
 for(const p of selected){
  const card=document.createElement('article');
  const [x,y,w,h]=p.rect;
  const size=83/Math.max(w,h);
  card.style.cssText='--team:#'+p.colors[0]+';--trim:#'+p.colors[1]+';--size:'+Math.min(9.8,167/p.name.length)+'cqw';
  card.innerHTML='<div class="art"><i class="stripe"></i><div class="num"><span>#</span>'+p.jersey+'</div><div class="face"><img alt=""></div></div><div class="name"></div><div class="team"></div>';
  const img=card.querySelector('img'),box=card.querySelector('.face');
  box.style.width=w*size+'cqw';box.style.height=h*size+'cqw';
  img.onload=()=>{img.style.cssText='width:'+size*img.naturalWidth+'cqw;left:-'+x*size+'cqw;top:-'+y*size+'cqw'};
  img.src='art/'+p.code+'.png';
  card.querySelector('.name').textContent=p.name;
  const team=card.querySelector('.team');
  team.innerHTML='<strong>'+p.code+'</strong> &nbsp;/&nbsp; '+(onlyQB?cities[Math.floor(p.id/10)]:p.position);
  grid.append(card);
 }
}
all.onclick=()=>{onlyQB=false;draw()};qb.onclick=()=>{onlyQB=true;draw()};club.onchange=search.oninput=draw;draw();
</script></html>`;
const pagePath=path.join(out,'index.html');
fs.writeFileSync(pagePath,html);
(async()=>{
 const browser=await chromium.launch({executablePath:'/usr/bin/google-chrome',headless:true,args:['--disable-dev-shm-usage']});
 try{
  const tab=await browser.newPage({viewport:{width:1248,height:900},deviceScaleFactor:1.5});
  const url=pathToFileURL(pagePath).href;
  const ready=()=>tab.evaluate(async()=>{await document.fonts.ready;await Promise.all([...document.images].map(i=>i.decode()));});
  await tab.goto(url+'#print');await ready();
  assert.deepEqual(await tab.locator('.name').allTextContents(),players.filter(p=>p.position==='QB').map(p=>p.name));
  await tab.screenshot({path:path.join(out,'Quarterbacks.png'),fullPage:true});
  await tab.goto('about:blank');await tab.goto(url);await ready();
  assert.equal(await tab.locator('article').count(),160);
  const overflow=await tab.locator('.name').evaluateAll(nodes=>nodes.filter(n=>n.scrollWidth>n.clientWidth).map(n=>n.textContent));
  console.log('Name overflows',overflow);
  await tab.fill('#search','Cummins');assert.deepEqual(await tab.locator('.name').allTextContents(),['Nico Cummins']);
  await tab.fill('#search','');await tab.click('#qb');await tab.selectOption('#club','BUF');
  assert.deepEqual(await tab.locator('.name').allTextContents(),['Josh Alien']);
  await tab.setViewportSize({width:390,height:820});await tab.selectOption('#club','');await ready();
  assert.equal(await tab.locator('article').count(),16);
  assert(await tab.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  console.log('160 players, 16 QBs, search, position and club filters passed');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
