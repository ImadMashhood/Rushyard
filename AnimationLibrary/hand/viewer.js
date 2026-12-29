'use strict'
const $=id=>document.getElementById(id),clips=hand.motions,cv=$('view'),g=cv.getContext('2d')
const labels={reference:'Reference action',variation:'Variation',staged:'Staged action',revise:'Needs revision',pending:'Awaiting review'}
const tones=['#bafa72','#76c9ff','#fc927c','#e6b5ff'],edges=[[0,18],[17,18],[18,19],[5,6],[5,11],[6,12],[11,12],[5,7],[7,9],[6,8],[8,10],[11,13],[13,15],[12,14],[14,16],[15,24],[16,25],[24,20],[25,21]]
let motion,body,film,filtered,frame=0,playing=true,yaw=-.39,tilt=.19,zoom=1,drag,prev=performance.now()
for(const cat of new Set(clips.map(m=>m.category)))$('category').add(new Option(cat,cat))
for(const [k,v] of Object.entries(labels))if(clips.some(c=>c.review?.[0]===k))$('status').add(new Option(v,k))
function list(){
 const q=$('q').value.toLowerCase(),cat=$('category').value,st=$('status').value
 filtered=clips.filter(m=>(!cat||cat===m.category)&&(!st||st===m.review?.[0])&&[m.id,m.name,m.category,m.cue].join(' ').toLowerCase().includes(q))
 $('count').textContent=filtered.length+' / '+clips.length+' motions'
 $('list').replaceChildren(...filtered.map(m=>{
 let b=document.createElement('button'),code=document.createElement('code'),name=document.createElement('span'),detail=document.createElement('small')
 b.id='clip-'+m.id;code.textContent=m.id;name.textContent=m.name
 detail.textContent=m.category+' · '+(m.frames/60).toFixed(2)+' s · '+m.actors+'P'
 name.append(detail);b.append(code,name);b.setAttribute('aria-pressed',motion?.id===m.id)
 b.onclick=()=>{choose(m);if(innerWidth<=800)$('code').scrollIntoView({block:'start'})}
 return b
 }))
}
function get(src){const s=document.createElement('script');s.src=src+'.js';s.onload=()=>s.remove();s.onerror=()=>{s.remove();$('scope').textContent='Missing track '+src};document.head.append(s)}
function loadHand(id,data){
 if(id!==motion.id)return
 body=data
 const old=body.previous,fit=motion.comparison
 $('change').textContent=!old?'':!old.changed?'Previous motion retained.':(motion.note.includes('Measured pose adjustments')&&fit?.scored?
   'Film fit · '+old.fit+' → '+fit.passed+' of '+fit.scored+' frames within tolerance on the same footage.':
   'Pass 2 · Select Previous pass to overlay the earlier poses in orange.')
}
function loadStudy(id,data){
 if(id!==motion.ref)return
 film=data
 const count=data.filter(f=>f.some(p=>p.some(Boolean))).length
 $('scope').textContent=count?'Film skeleton available for '+count+' of '+data.length+' source frames. Both views use the same percentage of their clip. Missing or uncertain joints are hidden.':'No measured joints in this excerpt. Showing the authored action alone.'
 if(!count)film=null
}
function choose(m){
 if(!m)return
 if(motion)$('clip-'+motion.id)?.setAttribute('aria-pressed','false')
 motion=m;body=null;film=null;frame=0
 $('clip-'+m.id)?.setAttribute('aria-pressed','true')
 $('code').textContent=m.id+'    /    '+m.category+'    /    '+m.actors+' player'+(m.actors>1?'s':'')
 $('title').textContent=m.name;$('cue').textContent=m.cue+'   →   '+m.exit
 $('reference').textContent='Film · '+m.ref.replace(':',' · frames ')
 $('assessment').textContent=labels[m.review?.[0]||'pending']
 const fit=m.comparison
 $('metric').textContent=fit?.scored?fit.passed+' / '+fit.scored+' measurable film frames met the tolerance for all visible points. '+fit.within+' / '+fit.points+' individual points met it.':'No eligible frame comparison for this source.'
 $('note').textContent=m.note;$('review').textContent=m.review?.[1]||''
 $('change').textContent='';$('match').disabled=!fit?.scored
 $('scope').textContent='';$('seek').max=m.frames-1
 $('files').textContent=m.files.join('\n')+'\n\n./"Play Handmade.sh" '+m.id
 get(m.id);get('ref-'+m.ref.replace(':','-'))
 history.replaceState(null,'','#'+m.id)
}
function move(dir){choose(filtered[(filtered.indexOf(motion)+dir+filtered.length)%filtered.length]);const b=$('clip-'+motion.id);if(b)$('list').scrollTop=b.offsetTop-$('list').offsetTop}
function stopAt(f){frame=Math.min(motion.frames-1,Math.max(0,Math.round(f)));play(false)}
function play(p){playing=p;$('play').textContent=p?'Pause':'Play'}
$('prev').onclick=()=>move(-1);$('next').onclick=()=>move(1)
$('q').oninput=$('category').onchange=$('status').onchange=list
$('event').onclick=()=>stopAt(motion.event*60);$('play').onclick=()=>play(!playing)
$('seek').oninput=e=>stopAt(+e.target.value);$('before').onclick=()=>stopAt(frame-1);$('after').onclick=()=>stopAt(frame+1)
$('match').onclick=()=>{if(motion.comparison?.scored){yaw=motion.comparison.view*Math.PI/180;tilt=0;zoom=1;$('study').checked=true}}
$('reset').onclick=()=>{yaw=-.39;tilt=.19;zoom=1}
$('download').onclick=()=>{if(!body)return;const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify({motion,...body,bones:hand.bones,parents:hand.parents},null,1)],{type:'application/json'}));a.download=motion.id+'.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),3000)}
addEventListener('keydown',e=>{if(e.target.matches('input,select,button'))return
 if(e.code==='Space')play(!playing);else if(['ArrowLeft','ArrowRight'].includes(e.code))stopAt(frame+(e.code==='ArrowRight'?1:-1));else return;e.preventDefault()})
cv.onpointerdown=e=>{drag=[e.clientX,e.clientY,yaw,tilt];cv.setPointerCapture(e.pointerId)}
cv.onpointermove=e=>{if(drag){yaw=drag[2]+(e.clientX-drag[0])*.011;tilt=Math.max(-.35,Math.min(1.5,drag[3]+(e.clientY-drag[1])*.009))}}
cv.onlostpointercapture=()=>drag=null
cv.onwheel=e=>{e.preventDefault();zoom=Math.min(4,Math.max(.42,zoom*Math.exp(-e.deltaY*.001)))}
function line(a,b,c,t=1){if(!a||!b)return;g.strokeStyle=c;g.lineWidth=t;g.beginPath();g.moveTo(...a);g.lineTo(...b);g.stroke()}
function dot(a,r,c){if(!a)return;g.fillStyle=c;g.beginPath();g.arc(...a,r,0,Math.PI*2);g.fill()}
function tag(str,x,y,col){g.fillStyle=col;g.font='600 12px system-ui';g.fillText(str,x,y)}
function render(i){
 const z=Math.min(2,devicePixelRatio),w=cv.clientWidth,h=cv.clientHeight
 if(cv.width!==Math.round(w*z)||cv.height!==Math.round(h*z)){cv.width=Math.round(w*z);cv.height=Math.round(h*z)}
 g.setTransform(z,0,0,z,0,0);g.clearRect(0,0,w,h)
 if(!body)return
 let show=film&&$('study').checked,u=show?w*.58:w
 const actors=body.actors.map(a=>a[i]),cx=actors.reduce((s,a)=>s+a[2][0],0)/actors.length,cy=actors.reduce((s,a)=>s+a[2][1],0)/actors.length
 const dx=Math.cos(yaw),dy=Math.sin(yaw),sp=Math.sin(tilt),cp=Math.cos(tilt)
 const radius=Math.max(1.1,...actors.map(a=>Math.hypot(a[2][0]-cx,a[2][1]-cy)+.87))
 const scale=zoom*Math.min((h-60)/2.25,u/(2*radius))
 function project([x,y,z]){x-=cx;y-=cy;return [u/2+scale*(dx*x-dy*y),h*.51-scale*((z-.94)*cp+(dy*x+dx*y)*sp)]}
 g.save();g.beginPath();g.rect(0,0,u,h);g.clip();g.lineCap='round'
 for(let a=-12;a<=12;a++){
 let x=Math.floor(cx)+a,y=Math.floor(cy)+a
 line(project([x,cy-15,0]),project([x,cy+15,0]),x%5?'#214447':'#377064',x%5?1:2)
 line(project([cx-15,y,0]),project([cx+15,y,0]),'#214447')
 }
 const old=body.previous
 if(old&&$('ghost').checked){
  g.save();g.globalAlpha=.82;g.setLineDash([5,3])
  for(const take of old.actors){
   const xy=[]
   old.joints.forEach((j,n)=>{xy[j]=project(take[i][n].map(v=>v/1000))})
   for(const j of old.joints)line(xy[hand.parents[j]],xy[j],'#ffad6f',Math.max(2,scale*.024))
   dot(xy[15],scale*.087,'#ffad6f')
  }
  g.restore()
 }
 actors.forEach((p,k)=>{
 const xy=p.map(project),color=tones[k%tones.length],thick=Math.max(2,scale*.046)
 if($('trace').checked)for(let t=Math.max(1,i-19);t<=i;t++)for(let j of [20,40])line(project(body.actors[k][t-1][j]),project(body.actors[k][t][j]),color+'77',1.7)
 for(let j=3;j<xy.length;j++){let small=j>=21&&j<=35||j>40
 line(xy[hand.parents[j]],xy[j],color,small?1:thick*(j===12||j===13?2.3:1))}
 for(let j of [3,4,5,7,8,9,17,18,20,37,38,40])dot(xy[j],thick*.78,color)
 dot(xy[15],scale*.116,color)
 })
 if(body.ball){const [x,y]=project(body.ball[i]);g.fillStyle='#fc9448';g.beginPath();g.ellipse(x,y,scale*.135,scale*.078,-.35,0,Math.PI*2);g.fill()}
 g.restore();tag('3D  /  '+motion.id,13,23,'#bafa72')
 if(show){
 g.fillStyle='#121d29';g.fillRect(u,0,w-u,h)
 const fi=Math.round(i*(film.length-1)/(motion.frames-1)),arr=film[fi],pts=arr.flat().filter(Boolean)
 const f0=Number(motion.ref.split(':')[1].split('-')[0])
 tag('2D  /  F'+(fi+f0),u+12,23,'#b8d8f4')
 if(pts.length){
 const xs=pts.map(p=>p[0]),ys=pts.map(p=>p[1]),x=Math.min(...xs),y=Math.min(...ys),dx=Math.max(...xs)-x,dy=Math.max(...ys)-y
 const s=Math.min((w-u-34)/Math.max(1,dx),(h-84)/Math.max(1,dy))
 for(let [k,b] of arr.entries()){
 let xy=b.map(p=>p&&[(w+u)/2+(p[0]-x-dx/2)*s,h*.51+(p[1]-y-dy/2)*s])
 for(let [l,r] of edges)line(xy[l],xy[r],tones[k%4],w<600?2:3)
 for(let j of [0,5,6,7,8,9,10,11,12,13,14,15,16,20,21,24,25])dot(xy[j],w<600?2.4:4,tones[k%4])
 }
 }else tag('No track',u+12,h/2,'#91a9c4')
 }
 const e=Math.round(motion.event*60)
 line([0,h-3],[w*i/(motion.frames-1),h-3],tones[0],5)
 const x=w*e/(motion.frames-1);line([x,h-13],[x,h],'#ffbc77',4)
}
function tick(now){
 if(playing&&body)frame=(frame+Math.min(100,now-prev)*.06*Number($('speed').value))%motion.frames
 prev=now;let i=Math.min(Math.round(frame),motion.frames-1)
 $('seek').value=i;$('time').textContent='F'+i+' / '+(motion.frames-1)+' · '+(i/60).toFixed(2)+' s';render(i);requestAnimationFrame(tick)
}
list();choose(clips.find(c=>c.id===location.hash.slice(1))||clips[0]);requestAnimationFrame(tick)
