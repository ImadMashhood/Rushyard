'use strict';
const $ = id=>document.getElementById(id), movie=$('movie'), canvas=$('rig');
const tabs=[...document.querySelectorAll('nav button')];
let current, group, skeleton, track, recording, frame=0, playing=true, last=0, speed=1;
let yaw=-.16,pitch=.12,zoom=1,drag,request,download;
const palette=['#baf964','#65c7ff','#ffac62'];
const pad=n=>String(n).padStart(2,'0');
const rate=()=>skeleton?current.fps:current.assets?30:current.fps;
const lengthFrames=()=>current.frames/(current.fps/rate());
function listing(){
  const text=$('find').value.trim().toLowerCase();
  const results=catalog.filter(d=>text?[d.name,d.category,d.group,d.source].join(' ').toLowerCase().includes(text):d.group===group);
  tabs.forEach(b=>b.setAttribute('aria-pressed',!text&&b.textContent===group));
  $('collection').textContent=text?'Results':group==='Drills'?'Unreal drills':group==='Training'?'Saved runners':'Play recordings';
  $('count').textContent=String(results.length).padStart(2,'0');
  const top=$('list').scrollTop; $('list').replaceChildren();
  for(const d of results){
    const b=document.createElement('button');
    b.dataset.id=d.id;
    b.setAttribute('aria-pressed',d===current);
    const thumb=d.film?'<img alt="" src="thumb/'+d.id+'.jpg">':'<span class="number">'+(d.options?'5.5':d.name.split(' · ')[1].split(' ')[0])+'</span>';
    b.innerHTML=thumb+'<div><b>'+d.name+'</b><small>'+d.category+' &nbsp;·&nbsp; '+(d.options?d.options.length+' takes':((d.frames-(d.film?0:1))/d.fps).toFixed(1)+' s')+'</small></div>';
    b.onclick=()=>{choose(d);if(innerWidth<=790)scrollTo(0,0)};
    $('list').append(b);
  }
  $('list').scrollTop=top;
  if(!results.length)$('list').textContent='No matching motion';
}
tabs.forEach(b=>b.onclick=()=>{
  $('find').value='';group=b.textContent;
  choose(catalog.find(d=>d.group===group));$('list').scrollTop=0;
});
$('find').oninput=listing;
function choose(d){
  const retainRig=!!(current?.assets&&d.assets&&skeleton);
  current=d;group=d.group;track=null;recording=d.tracks;frame=0;
  $('title').textContent=d.name;$('source').textContent=d.source;
  $('toggle').hidden=!(d.film&&d.tracks);
  $('attempt').hidden=!d.options;
  $('attempt').replaceChildren();
  for(const o of d.options||[]){
    const label='Round '+o.round+'   ·   Lane '+o.lane+'   ·   '+o.score.toFixed(1)+' pts'+(o.key===recording?'   ·   Selected checkpoint':'');
    $('attempt').add(new Option(label,o.key,false,o.key===recording));
  }
  movie.pause();
  $('mp4').hidden=!d.film;
  if(d.film){
    movie.src='film/'+d.id+'.mp4';$('mp4').href=movie.src;
    movie.playbackRate=speed;
  }
  if(d.assets){$('raw').href='curves/'+d.id+'.zip';$('raw').textContent='Bone tracks ↓'}
  $('riginfo').textContent=d.assets?'Unreal 5.9  /  SK_AthletePro  /  '+d.assets.join('  ·  '):'';
  resetView();
  mode(!d.film||retainRig,0);
  listing();
  try{history.replaceState(null,'','#'+d.id)}catch{}
}
function resetView(){yaw=current.id==='14'||current.id==='13'?-.55:-.16;pitch=.12;zoom=1;draw()}
$('attempt').onchange=()=>{
  recording=$('attempt').value;track=null;mode(true,0)
};
function mode(rig,seconds){
  movie.pause();skeleton=rig;
  movie.hidden=rig;canvas.hidden=!rig;
  $('video').setAttribute('aria-pressed',!rig);$('bones').setAttribute('aria-pressed',rig);
  $('tools').hidden=!rig||current.category==='Gen 5';
  $('raw').hidden=!current.assets;
  $('seek').max=lengthFrames()-1;
  $('detail').textContent=rig?(current.assets?current.assets.length+' player'+(current.assets.length===1?'':'s')+' · 56 bones each · 60 Hz':'23 joints · 30 Hz'):'Film · '+rate()+' fps';
  $('note').textContent=current.assets?(rig?'The camera follows the lead player in green. All players share the same field coordinates.':'The film shows every second frame of the 60 Hz drill. Switch to the 3D rig for all 144 poses.'):(rig?'Reading recorded positions…':'Original recording');
  $('events').replaceChildren();
  const cues=current.events.slice();
  if(current.id==='runner2'&&current.options.find(o=>o.key===recording).lane%2===0)cues.push([261,'Brake']);
  for(const [tick,label] of cues){
    const i=Math.min(lengthFrames()-1,Math.ceil(tick*rate()/current.fps));
    const b=document.createElement('button');b.innerHTML='<span>'+(tick/current.fps).toFixed(2)+'s</span>'+label;
    b.onclick=()=>{if(current.assets&&!skeleton&&tick%2) mode(true,tick/current.fps);seek(skeleton?tick:i)};
    $('events').append(b);
  }
  if(rig&&!track){
    if(request)request.remove();
    request=document.createElement('script');request.src='tracks/'+recording+'.js';
    request.onerror=()=>{$('note').textContent='Could not load this track.'};
    document.body.append(request);
  }
  seek(Math.round(seconds*rate()),false);
  play(playing);
}
window.accept=d=>{
  if(d.id!==recording)return;
  track=d;
  if(!current.assets){
    if(download)URL.revokeObjectURL(download);
    download=URL.createObjectURL(new Blob([JSON.stringify({...d,fps:30,units:'m'})],{type:'application/json'}));
    $('raw').hidden=false;$('raw').href=download;$('raw').download=recording+'.json';$('raw').textContent='Joint positions ↓';
  }
  draw();
};
function seek(value,pause=true){
  if(pause)play(false);
  frame=Math.max(0,Math.min(lengthFrames()-1,value));
  if(!skeleton)movie.currentTime=(frame+.01)/rate();
  readout();draw();
}
function readout(){
  const n=Math.floor(frame+.00001);$('seek').value=n;
  $('counter').textContent=String(Math.round(n*current.fps/rate())).padStart(3,'0')+' / '+(current.frames-1)+'  ·  '+(n/rate()).toFixed(2)+'s';
}
function play(on){
  if(!on&&!skeleton&&playing&&!movie.seeking&&movie.readyState>=2){
    frame=Math.min(lengthFrames()-1,Math.round(movie.currentTime*rate()));
    movie.currentTime=(frame+.1)/rate();readout();
  }
  playing=on;$('play').textContent=on?'Pause':'Play';
  if(skeleton||!on)movie.pause();
  else{
    const src=movie.src;
    movie.playbackRate=speed;
    movie.play().catch(e=>{if(!skeleton&&movie.src===src&&e.name!=='AbortError')play(false)});
  }
}
$('seek').oninput=e=>seek(+e.target.value);
$('play').onclick=()=>play(!playing);
movie.onclick=$('play').onclick;
$('video').onclick=()=>mode(false,frame/rate());
$('bones').onclick=()=>mode(true,frame/rate());
$('back').onclick=()=>seek((Math.floor(frame)+lengthFrames()-1)%lengthFrames());
$('next').onclick=()=>seek((Math.floor(frame)+1)%lengthFrames());
$('speed').onchange=e=>{speed=+e.target.value;movie.playbackRate=speed};
$('expand').onclick=()=>{
  if(document.fullscreenElement)document.exitFullscreen();
  else if(document.querySelector('.screen').requestFullscreen)document.querySelector('.screen').requestFullscreen();
  else if(!skeleton&&movie.webkitEnterFullscreen)movie.webkitEnterFullscreen();
};
document.addEventListener('keydown',e=>{
  if(e.altKey||e.metaKey||e.ctrlKey||e.target.matches('#find,select'))return;
  const key={'ArrowLeft':'back','ArrowRight':'next',Space:'play'}[e.code];
  if(key){e.preventDefault();$(key).click()}
});
$('reset').onclick=resetView;
function magnify(k){zoom=Math.min(4,Math.max(.22,zoom*k));draw()}
$('plus').onclick=()=>magnify(1.25);$('minus').onclick=()=>magnify(.8);
canvas.onpointerdown=e=>{canvas.setPointerCapture(e.pointerId);drag=[e.clientX,e.clientY,yaw,pitch]};
canvas.onpointermove=e=>{
  if(!drag||track?.planar)return;
  yaw=drag[2]+(e.clientX-drag[0])*.009;
  pitch=Math.max(-.4,Math.min(1.56,drag[3]+(e.clientY-drag[1])*.009));draw()
};
canvas.onlostpointercapture=()=>{drag=null};
canvas.onwheel=e=>{if(track?.planar)return;e.preventDefault();magnify(Math.exp(-.001*e.deltaY))};
function draw(){
  if(!skeleton)return;
  const w=canvas.clientWidth,h=canvas.clientHeight;
  const ratio=Math.min(2,devicePixelRatio||1);
  if(!w||!h)return;
  if(canvas.width!==Math.round(w*ratio)||canvas.height!==Math.round(h*ratio)){
    canvas.width=Math.round(w*ratio);canvas.height=Math.round(h*ratio);
  }
  const g=canvas.getContext('2d');g.setTransform(ratio,0,0,ratio,0,0);
  g.fillStyle='#0d1b21';g.fillRect(0,0,w,h);
  if(!track)return;
  const i=Math.floor(frame),lead=track.actors[0].xyz[i][track.hip];
  const u=track.planar?0:yaw,v=track.planar?0:pitch;
  const c=Math.cos(u),s=Math.sin(u),cv=Math.cos(v),sv=Math.sin(v);
  const unit=h*(track.actors.length>1?.275:.34)*(track.planar?1:zoom);
  function pt([x,y,z]){
    x-=lead[0];y-=lead[1];z-=.95;
    const along=x*c+y*s,deep=-x*s+y*c;
    return [w*.48+unit*along,h*.51-unit*(z*cv+deep*sv),deep*cv-z*sv];
  }
  function line(a,b,color,width){
    g.strokeStyle=color;g.lineWidth=width;g.beginPath();g.moveTo(a[0],a[1]);g.lineTo(b[0],b[1]);g.stroke();
  }
  function dot(p,color,r){
    g.beginPath();g.arc(p[0],p[1],r,0,2*Math.PI);g.fillStyle=color;g.fill();
  }
  const xx=Math.round(lead[0]),yy=Math.round(lead[1]);
  if(!track.planar){
    for(let j=-26;j<=26;j++){
      line(pt([xx+j,yy-26,0]),pt([xx+j,yy+26,0]),(xx+j)%5?'#1d3439':'#304a4b',1);
      line(pt([xx-26,yy+j,0]),pt([xx+26,yy+j,0]),(yy+j)%5?'#1d3439':'#304a4b',1);
    }
  }
  line(pt([xx-28,yy,0]),pt([xx+28,yy,0]),'#56817e',1.3);
  for(let x=xx-20;x<=xx+20;x++){
    const p=pt([x,yy,0]);line(p,[p[0],p[1]+7],'#64857f',2);
  }
  const parts=[];
  for(const [a,actor] of track.actors.entries()){
    const pts=actor.xyz[i].map(pt);
    pts.forEach((p,j)=>{
      const parent=track.parents[j],name=track.bones[j];
      if(parent<0||j<=track.hip||name==='Helmet')return;
      const thin=/Thumb|Index|Pinky|Ring|Middle/.test(name);
      const width=Math.max(1,unit*(thin?.009:.043));
      parts.push({z:p[2],paint:()=>{
        line(pts[parent],p,'#081319',width+2.5);
        line(pts[parent],p,palette[a],width);
        dot(p,thin?palette[a]:'#e6f2ef',name==='Head'?unit*.099:width*.63);
      }});
    });
  }
  parts.sort((a,b)=>b.z-a.z).forEach(b=>b.paint());
  if(track.ball?.[i])dot(pt(track.ball[i]),'#ff9447',unit*.085);
  g.font='600 '+Math.max(10,w*.015)+'px monospace';g.fillStyle='#acc2c7';
  g.fillText(track.planar?'SIDE VIEW   /   XZ':'JOINTS   /   '+track.bones.length+' PER PLAYER',16,24);
  if(track.target){
    const prev=track.actors[0].xyz[Math.max(0,i-15)][0],actual=Math.hypot(lead[0]-prev[0],lead[1]-prev[1])*30/Math.max(1,Math.min(15,i));
    $('note').textContent='Requested '+track.target[Math.min(i,299)][1].toFixed(2)+' m/s  ·  Measured '+actual.toFixed(2)+' m/s  ·  Recorded joint positions';
  }else if(track.planar)$('note').textContent='This test saved horizontal travel and height only. Depth was not recorded.';
}
function animate(now){
  const elapsed=Math.min(.1,(now-last)/1000);last=now;
  if(playing&&!document.hidden){
    if(skeleton&&track)frame=(frame+elapsed*speed*rate())%lengthFrames();
    if(!skeleton)frame=Math.min(lengthFrames()-1,movie.currentTime*rate());
    readout();draw();
  }
  requestAnimationFrame(animate);
}
window.onresize=draw;
document.addEventListener('fullscreenchange',draw);
choose(catalog.find(d=>d.id===location.hash.slice(1))||catalog[0]);
requestAnimationFrame(animate);
