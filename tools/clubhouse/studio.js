'use strict';
const $=s=>document.querySelector(s);
const grid=$('#cards'), player=$('#player'), pair=$('#pair'), alias=$('#alias'), note=$('#suggestion');
const club=$('#club'), pos=$('#position'), search=$('#query');
const params=new URLSearchParams(location.hash.slice(1));
if(params.has('key')){
  localStorage.setItem('rushyard-access',params.get('key'));
  history.replaceState(null,'',location.pathname);
}
const poster=location.search==='?poster';
if(poster)document.body.classList.add('poster');
const key=localStorage.getItem('rushyard-access')||'';
const assets=new Map(), clubs=new Map();
let versions={};
let players=[], marks={}, listing=[], index=0, mode=poster?'teams':'roster', active=null, busy=false;
function node(tag,cls,text){
  const el=document.createElement(tag);
  if(cls)el.className=cls;
  if(text!=null)el.textContent=text;
  return el;
}
async function api(path,change){
  const options={headers:{'X-Rushyard-Key':key}};
  if(change){
    options.method='POST';options.headers['Content-Type']='application/json';options.body=JSON.stringify(change);
  }
  const r=await fetch(path,options);
  if(!r.ok)throw new Error((await r.json()).error||'Request failed');
  return r;
}
function sprite(id,rect,limit){
  const box=node('span','sprite'), img=node('img');
  const [x,y,w,h]=rect, f=limit/Math.max(w,h);
  box.style.width=w*f+'cqw';box.style.height=h*f+'cqw';
  img.alt='';img.draggable=false;
  img.onload=()=>{img.style.cssText='width:'+img.naturalWidth*f+'cqw;left:-'+x*f+'cqw;top:-'+y*f+'cqw';box.dataset.ready='yes'};
  const load=()=>{
    if(!assets.has(id))assets.set(id,api('/art/'+id+'.png?v='+versions[id]).then(r=>r.blob()).then(b=>URL.createObjectURL(b)));
    assets.get(id).then(src=>img.src=src).catch(()=>{assets.delete(id);announce('Artwork could not load. Check your connection and reload.')});
  };
  box.append(img);
  if(poster || assets.has(id))load();
  else{box.start=load;observer.observe(box)}
  return box;
}
const observer=new IntersectionObserver(entries=>{
  for(const e of entries)if(e.isIntersecting){observer.unobserve(e.target);e.target.start()}
},{rootMargin:'400px'});
function announce(msg){$('#banner').hidden=!msg;$('#banner').textContent=msg}
function changed(p){return p.name!==p.original || !!p.note}
function colors(el,p){
  el.style.setProperty('--team','#'+p.colors[0]);el.style.setProperty('--trim','#'+p.colors[1]);
}
function art(p,large=false){
  const block=node('div','art'), n=node('span','num');
  n.append(node('small','','#'),p.jersey);
  block.append(node('div','stripe'),n,sprite(p.code,p.rect,large?94:84));
  if(changed(p)&&!large)block.append(node('span','tag',p.note?'Art note':'Renamed'));
  return block;
}
function footer(p){
  const foot=node('div','foot'), meta=node('div','meta'), unit=node('small');
  unit.append(node('b','',p.code),'  /  '+p.position);
  const name=node('strong','',p.name);
  name.style.setProperty('--size',Math.max(5.7,Math.min(8.2,124/p.name.length))+'cqw');
  meta.append(name);
  if(p.realName)meta.append(node('span','realName',p.realName));
  meta.append(unit);foot.append(sprite(p.division,marks[p.code],19),meta);
  return foot;
}
function teamCard(p){
  const card=node('button','card clubCard');
  colors(card,p);card.title='View '+p.club+' players';
  const label=node('strong','',p.club);
  if(p.code==='LV'){
    const small=node('span','','p');
    small.style.cssText='font-size:10%;text-transform:lowercase';
    const wordmark=node('span','','Las Vegas Rap');
    wordmark.append(small,'ers');
    label.replaceChildren(wordmark);
  }
  card.style.setProperty('--size',Math.max(5.4,Math.min(9.4,178/p.club.length))+'cqw');
  card.append(sprite(p.division,marks[p.code],63),label,node('small','',p.code+'  /  AFD '+p.division));
  card.onclick=()=>{reset();club.value=p.code;tab('roster');window.scrollTo(0,0)};
  return card;
}
function playerCard(p,i){
  const card=node('button','card');
  colors(card,p);card.append(art(p),footer(p));card.onclick=()=>openAt(i);
  card.setAttribute('aria-label','Edit '+p.name+(p.realName?', '+p.realName:'')+', '+p.code+' '+p.position);
  return card;
}
function searchable(text){return text.toLowerCase().replace(/[.'’]/g,'')}
function draw(){
  observer.disconnect();
  const teams=mode==='teams', edits=mode==='changes', q=searchable(search.value.trim());
  for(const btn of document.querySelectorAll('nav button'))btn.setAttribute('aria-pressed',btn.id===mode);
  $('#numChanges').textContent=players.filter(changed).length;
  $('#title').textContent=teams?'Team logos':edits?'Changes':'Players';
  $('.tools').hidden=teams;
  $('#export').hidden=!edits;
  grid.classList.toggle('logos',teams);
  listing=players.filter(p=>(!edits||changed(p))&&(!club.value||p.code===club.value)&&(!pos.value||p.position===pos.value)
    &&searchable([p.name,p.realName,p.original,p.club,p.code,p.position,'#'+p.jersey].join(' ')).includes(q));
  const items=teams?[...clubs.values()]:listing;
  $('#count').textContent=teams?'16 clubs':items.length+' / '+players.length;
  $('#intro').textContent=teams?'Choose a team to see its players.':edits?'Saved renames and portrait notes. Export includes every changed player.':'Select a player to rename them or suggest a change to their portrait.';
  grid.replaceChildren(...items.map(teams?teamCard:playerCard));
  if(!items.length)grid.append(node('p','',edits&&!players.some(changed)?'Saved changes will appear here.':'No matches. Try resetting the filters.'));
}
function reset(){search.value=club.value=pos.value=''}
function tab(next){mode=next;draw()}
function dirty(){return active && (alias.value!==active.name||note.value!==active.note)}
function canLeave(){return !busy&&(!dirty()||confirm('Discard your unsaved changes?'))}
function status(text,error=false){$('#status').textContent=text;$('#status').classList.toggle('error',error)}
function openAt(i){
  index=(i+listing.length)%listing.length;
  active=listing[index];
  const p=active, hero=$('#hero');
  colors(hero,p);hero.replaceChildren(art(p,true),footer(p));
  $('#unit').textContent=p.club;
  $('#progress').textContent=(index+1)+' of '+listing.length;
  alias.value=p.name;note.value=p.note;
  $('#first').textContent='Original alias · '+p.original;
  $('#restore').hidden=alias.value===p.original;
  status('');
  if(!player.open)player.showModal();
  player.scrollTop=0;
}
function closePlayer(){if(canLeave())player.close()}
player.oncancel=e=>{e.preventDefault();closePlayer()};
player.onclose=()=>{active=null;draw()};
$('#player .close').onclick=closePlayer;
$('.previous').onclick=()=>{if(canLeave())openAt(index-1)};
$('.next').onclick=()=>{if(canLeave())openAt(index+1)};
$('#restore').onclick=()=>{alias.value=active.original;alias.dispatchEvent(new Event('input'));alias.focus()};
alias.oninput=note.oninput=()=>{$('#restore').hidden=alias.value===active.original;status(dirty()?'Unsaved changes':'')};
window.onbeforeunload=e=>{if(dirty()){e.preventDefault();e.returnValue=true}};
$('#form').onsubmit=async e=>{
  e.preventDefault();if(busy)return;
  if(!alias.value.trim()){status('Enter a player name.',true);alias.focus();return}
  busy=true;status('Saving…');
  const controls=[alias,note,$('#advance'),$('#save'),$('#restore')];
  controls.forEach(c=>c.disabled=true);
  try{
    if(dirty()){
      const r=await api('/api/player',{id:active.id,name:alias.value,note:note.value,revision:active.revision});
      Object.assign(active,await r.json());
    }
    if(e.submitter===$('#advance') && index+1===listing.length){player.close();return}
    openAt(index+(e.submitter===$('#advance')?1:0));status(e.submitter===$('#advance')?'Previous player saved.':'Saved.');
  }catch(err){status(err.message,true)}
  finally{busy=false;controls.forEach(c=>c.disabled=false)}
};
for(const btn of document.querySelectorAll('nav button'))btn.onclick=()=>{reset();tab(btn.id)};
$('#reset').onclick=()=>{reset();draw()};
search.oninput=club.onchange=pos.onchange=draw;
$('#export').onclick=()=>{
  const edits=players.filter(changed).map(({id,club,position,jersey,original,name,note})=>({id,club,position,jersey,original,name,note}));
  const a=node('a');a.href=URL.createObjectURL(new Blob([JSON.stringify(edits,null,2)],{type:'application/json'}));
  a.download='Rushyard roster changes.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),5000);
};
$('#pair .close').onclick=()=>pair.close();
$('#connect').onclick=async()=>{
  try{
    const r=await (await api('/api/connect')).json();
    $('#code').replaceChildren(new DOMParser().parseFromString(r.qr,'image/svg+xml').documentElement);
    const copy=$('#copy');copy.textContent='Copy private link';
    copy.onclick=async()=>{try{await navigator.clipboard.writeText(r.url);copy.textContent='Copied'}catch{prompt('Private link',r.url)}};
    pair.showModal();
  }catch(err){announce(err.message)}
};
async function init(){
  const data=await (await api('/api/roster')).json();
  players=data.players;marks=data.marks;versions=data.versions||{};
  for(const p of players)if(!clubs.has(p.code))clubs.set(p.code,p);
  for(const p of clubs.values())club.add(new Option(p.club,p.code));
  for(const role of [...new Set(players.map(p=>p.position))].sort())pos.add(new Option(role,role));
  $('#connect').hidden=!data.host;
  announce('');draw();
}
init().catch(err=>announce(err.message));
