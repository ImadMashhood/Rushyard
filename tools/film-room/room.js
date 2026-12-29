import * as T from 'three'
const $=id=>document.getElementById(id)
const vec=(...v)=>new T.Vector3(...v)
const parents=[-1,0,1,2,3,2,2,5,6,7,8,9,10,0,0,13,14,15,16,17,18]
for(let j=21;j<51;j++)parents.push((j-21)%3?j-1:j<36?11:12)
const on=id=>$(id).getAttribute('aria-pressed')==='true'
const toggle=id=>$(id).setAttribute('aria-pressed',String(!on(id)))
const unpack=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0))
const revision=document.documentElement.dataset.revision
let reloading=false
async function latest(){
 const r=await fetch('revision.json',{cache:'no-store'})
 if(!r.ok)throw Error('Could not reach the Film Room catalog.')
 const info=await r.json()
 if(info.revision!==revision&&!reloading){
  reloading=true
  // Changing only the fragment leaves the old decoder and clip list alive.
  const url=new URL(location.href)
  url.searchParams.set('v',info.revision)
  if(ready)url.hash=frameLink()
  location.replace(url)
 }
 return info
}
function checkForUpdate(){
 if(!document.hidden&&!reloading)latest().catch(()=>{}) // An offline tab can keep playing.
}
function fail(e,retry=()=>location.reload()){
 $('error').hidden=false
 $('error').querySelector('span').textContent=e.message
 $('retry').onclick=retry
}
async function verified(path,hash,length){
 // Old recordings can reuse the same ID but have a different skeleton,
 // or have identical frame counts while describing a completely new move.
 const url=path+'?v='+hash
 for(const cache of ['default','reload']){
  const r=await fetch(url,{cache})
  if(!r.ok)continue
  const bytes=await r.arrayBuffer()
  if(length!==undefined&&bytes.byteLength!==length)continue
  if(globalThis.crypto?.subtle){
   const digest=new Uint8Array(await crypto.subtle.digest('SHA-256',bytes))
   if(!Array.from(digest,b=>b.toString(16).padStart(2,'0')).join('').startsWith(hash))continue
  }
  return bytes
 }
 throw Error('Could not load the current '+path.split('/').pop()+'.')
}
const opt=(id,k,t)=>$(id).add(new Option(t,k))
const text=(id,t)=>$(id).textContent=t
let rig,kit,away,renderer,clips,panels=[],frame=0,playing=true,seq=0,ready=false,dirty=true
let yaw=-1.17,pitch=.17,zoom=1
function jersey(defender=false){
 const colors=[0xb8142e,0xffcb5b,0xf3c96a,0xfff5e2,0x210c12,0x1b1822,0xfff3e3,0x281123,0x95112a,0x181625,0x995636,0xf3f1de,0x352330,0xbac0cb,0x181523].map(c=>new T.Color(c))
 if(defender){
  colors[0].set(0xf1f4ff);colors[1].set(0x2063bf);colors[2].set(0x1733a5);colors[8].set(0x3059b9)
 }
 const src=unpack(rig.verts),v=new DataView(src.buffer),p=[],col=[],j=[],w=[]
 for(let i=0;i<src.length;i+=15){
  for(let k=0;k<3;k++)p.push(v.getInt16(i+k*2,true)/1000)
  col.push(...colors[src[i+14]].toArray())
  for(let k=0;k<4;k++){j.push(src[i+k+6]);w.push(src[i+k+10]/255)}
 }
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.Float32BufferAttribute(p,3))
 g.setAttribute('color',new T.Float32BufferAttribute(col,3))
 g.setAttribute('skinIndex',new T.Uint16BufferAttribute(j,4))
 g.setAttribute('skinWeight',new T.Float32BufferAttribute(w,4))
 g.setIndex(new T.BufferAttribute(new Uint32Array(unpack(rig.index).buffer),1))
 g.computeVertexNormals()
 return g
}
const sphere=new T.SphereGeometry(1,26,16)
function athlete(scene,i){
 const add=item=>{scene.add(item);return item}
 const player=add(new T.SkinnedMesh(kit,new T.MeshStandardMaterial({vertexColors:true,side:T.DoubleSide,roughness:.65})))
 player.frustumCulled=false
 const bones=rig.bind.map(p=>{const b=add(new T.Bone());b.position.fromArray(p);b.updateMatrixWorld();return b})
 player.bind(new T.Skeleton(bones))
 const points=new T.BufferGeometry(),lines=new T.BufferGeometry()
 for(const [g,n] of [[points,51],[lines,100]])g.setAttribute('position',new T.Float32BufferAttribute(new Float32Array(n*3),3))
 const color=[0xd1fc56,0x67e0ff,0xff9a57,0xde9fff][i]
 const wire=add(new T.LineSegments(lines,new T.LineBasicMaterial({color,depthTest:false,transparent:true})))
 const nodes=add(new T.Points(points,new T.PointsMaterial({color,size:.028,depthTest:false,transparent:true})))
 nodes.frustumCulled=wire.frustumCulled=false;nodes.renderOrder=6;wire.renderOrder=5
 // Match the secondary impact volumes, using the head as a proxy for the helmet.
 const parts=[[4,4,.174],[0,0,.205],[2,2,.235],[2,3,.223],[2,0,.196]]
 for(let l=0;l<2;l++)parts.push([7+l,7+l,.15],[13+l,15+l,.144],[15+l,15+l,.12],
  [15+l,17+l,.091],[9+l,9+l,.096],[9+l,11+l,.084])
 const shells=add(new T.InstancedMesh(sphere,new T.MeshBasicMaterial({color,opacity:.21,depthWrite:false,transparent:true}),parts.length))
 shells.frustumCulled=false;shells.renderOrder=3
 const trans=new T.Matrix4(),mid=vec()
 const shadow=add(new T.Mesh(new T.CircleGeometry(.48,50),new T.MeshBasicMaterial({transparent:true,opacity:.42,color:0x041519,depthWrite:false})))
 shadow.scale.y=.61
 return (a,k,show,defender,full)=>{
  player.geometry=defender?away:kit
  player.visible=show&&on('mesh')
  wire.visible=nodes.visible=show&&on('rig')
  shells.visible=show&&on("pads")
  shadow.visible=show
  if(!show)return
  const alpha=+$('opacity').value/100
  player.material.opacity=alpha
  if(player.material.transparent!==(alpha<1)){player.material.transparent=alpha<1;player.material.needsUpdate=true}
  points.setDrawRange(0,full?51:21);lines.setDrawRange(0,full?100:40)
  for(let j=0;j<51;j++){
   const b=bones[j],at=k+7*j
   if(full||j<21){
    b.position.fromArray(a,at);b.quaternion.fromArray(a,at+3).normalize()
   }else{
    const wrist=j<36?11:12
    b.quaternion.copy(bones[wrist].quaternion)
    b.position.fromArray(rig.bind[j]).sub(mid.fromArray(rig.bind[wrist])).applyQuaternion(b.quaternion).add(bones[wrist].position)
   }
   b.position.toArray(points.attributes.position.array,j*3)
   if(j){
    b.position.toArray(lines.attributes.position.array,6*(j-1))
    bones[parents[j]].position.toArray(lines.attributes.position.array,6*(j-1)+3)
   }
  }
  if(shells.visible){
   parts.forEach(([j,l,r],slot)=>{
    mid.copy(bones[j].position).lerp(bones[l].position,.5)
    shells.setMatrixAt(slot,trans.makeScale(r,r,r).setPosition(mid))
   })
   shells.instanceMatrix.needsUpdate=true
  }
  shadow.position.copy(bones[0].position);shadow.position.z=.003
  shadow.material.opacity=.45/(1+Math.max(0,Math.min(bones[17].position.z,bones[18].position.z)-.12)*4)
  lines.attributes.position.needsUpdate=points.attributes.position.needsUpdate=true
 }
}
function turf(){
 const tile=document.createElement('canvas');tile.width=tile.height=1024
 const c=tile.getContext('2d')
 c.fillStyle='#21403b';c.fillRect(0,0,1024,1024)
 c.fillStyle='#25433e';c.fillRect(512,0,512,1024)
 let seed=99173
 function random(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296}
 for(let i=0;i<190000;i++){
  c.fillStyle=i%2?'#000b0b2e':'#a0cabe15'
  c.fillRect(random()*1024,random()*1024,1,2)
 }
 for(let i=0;i<10;i++){
  c.fillStyle=i%5?'#6d8f8040':'#b0cbbb89'
  c.fillRect(i*102.4,0,i%5?1:4,1024)
  c.fillStyle='#6d8f8040';c.fillRect(0,i*102.4,1024,1)
  c.fillStyle='#c8e2d4a6';c.fillRect(i*102.4,482,4,60)
 }
 const map=new T.CanvasTexture(tile)
 map.wrapS=map.wrapT=T.RepeatWrapping;map.repeat.set(20,20);map.anisotropy=4;map.colorSpace=T.SRGBColorSpace
 return new T.Mesh(new T.PlaneGeometry(182.88,182.88),new T.MeshBasicMaterial({map}))
}
function stage(){
 const scene=new T.Scene(),cam=new T.PerspectiveCamera(35,1,.02,120)
 cam.up.set(0,0,1);scene.background=new T.Color(0x111d22)
 scene.fog=new T.FogExp2(0x111d22,.071)
 const key=new T.DirectionalLight(0xfff1da,2.6);key.position.set(2,-4,5)
 const rim=new T.DirectionalLight(0xb2d9ff,3);rim.position.set(-3,2,2)
 const sky=new T.HemisphereLight(0xf2f6ff,0xb3b9a6,1.42);sky.position.set(0,0,1)
 const grass=turf()
 scene.add(key,rim,sky,grass)
 const ball=new T.Group()
 const bytes=unpack(rig.ball),v=new DataView(bytes.buffer)
 for(let at=0;at<v.byteLength;){
  const mat=v.getInt32(at+4,true),n=v.getInt32(at+8,true),count=v.getInt32(at+12,true)
  at+=16
  const p=[],nn=[],g=new T.BufferGeometry()
  for(let i=0;i<n;i++,at+=24){
   for(let k=0;k<3;k++){
    const sign=k===1?-1:1
    p.push(sign*v.getFloat32(at+4*k,true)*.805)
    nn.push(sign*v.getFloat32(at+12+4*k,true))
   }
  }
  g.setAttribute('position',new T.Float32BufferAttribute(p,3))
  g.setAttribute('normal',new T.Float32BufferAttribute(nn,3))
  // Flip winding after the Unreal Y-axis reflection so the front faces receive light.
  const ids=new Uint32Array(bytes.buffer,at,count)
  for(let i=0;i<count;i+=3)[ids[i],ids[i+2]]=[ids[i+2],ids[i]]
  g.setIndex(new T.BufferAttribute(ids,1))
  at+=4*count
  ball.add(new T.Mesh(g,new T.MeshStandardMaterial({color:mat===3?0xfff6e4:0x9d4726,roughness:.63,side:T.DoubleSide})))
 }
 scene.add(ball)
 const players=[]
 return {scene,cam,draw(tape,f,w,h){
  const {clip:c,a}=tape,step=c.fmt==='ue'?364:147,base=(7+c.cast*step)*f
  while(players.length<c.cast)players.push(athlete(scene,players.length))
  players.forEach((p,i)=>{
   const defense=c.group==='Contact'?i>0:c.group==='Game film'?i>0&&i===c.cast-1:
    c.group==='Special teams'&&['RY146','RY147'].includes(c.id)&&i===0
   p(a,base+7+i*step,i<c.cast,defense,step===364)
  })
  ball.position.fromArray(a,base);ball.quaternion.fromArray(a,base+3).normalize()
  ball.visible=on('ball')&&c.id!=='RY005'&&!c.group.endsWith('reactions')
  let focus=+$('focus').value
  if(focus>=c.cast)focus=0
  let center=vec().fromArray(a,base+7+step*Math.max(0,focus))
  let span=0
  if(focus<0){
   const box=new T.Box3()
   for(let i=0;i<c.cast;i++)box.expandByPoint(vec().fromArray(a,base+7+step*i))
   box.getCenter(center);span=box.getSize(vec()).length()
  }
  // Leave headroom for raised gloves below the camera controls.
  const jumping=c.movement==='Jumping'
  center.z=(jumping ? .88 : .72)+center.z*.31
  grass.position.x=Math.round(center.x/9.144)*9.144;grass.position.y=Math.round(center.y/9.144)*9.144;grass.position.z=-.014
  cam.aspect=w/h;cam.updateProjectionMatrix()
  const close=on('grip')&&ball.visible
  if(close)center.copy(ball.position)
  const dist=zoom*(close?Math.max(1.18,.84/cam.aspect):Math.max((jumping?4.8:4.16)+span*.59,(2.5+span*1.71)/cam.aspect))
  cam.position.copy(center).addScaledVector(vec(Math.cos(yaw)*Math.cos(pitch),Math.sin(yaw)*Math.cos(pitch),Math.sin(pitch)),dist)
  cam.lookAt(center)
  renderer.render(scene,cam)
 }}
}
async function read(c){
 const stride=c.fmt==='study'?163:7+c.cast*(c.fmt==='ue'?364:147)
 const bytes=await verified((c.archived?'previous/':'')+'clips/'+c.id+'.bin',c.hash,c.n*stride*4)
 if(c.fmt==='ue'||c.fmt==='old')return {clip:c,a:new Float32Array(bytes)}
 const src=new Float32Array(bytes)
 const a=new Float32Array(c.n*154)
 for(let i=0;i<c.n;i++){
  const o=i*163,k=i*154
  const xyz=(q,p)=>{for(let m=0;m<3;m++)a[q+m]=src[p+m]}
  xyz(k,o+159)
  for(let j=0;j<21;j++){
   xyz(k+7+j*7,o+j*3)
   new T.Quaternion().fromArray(src,o+75+j*4).normalize().toArray(a,k+10+j*7)
  }
  if(i<c.event){
   const v=vec().fromArray(src,o+322).sub(vec().fromArray(src,o+159)).normalize()
   new T.Quaternion().setFromUnitVectors(vec(1,0,0),v).toArray(a,k+3)
  }else a.set(a.subarray(k+24,k+28),k+3)
 }
 return {clip:c,a}
}
let primary,secondary,refs
function frameLink(){
 const mode=secondary?(secondary.clip.archived?'previous':secondary.clip.id):on('track')?'source':''
 return primary.clip.id+'/'+Math.floor(frame)+(mode?'/'+mode:'')
}
import {referenceFrame} from './source.js'
function telemetry(c,f){
 const status=$('stats')
 if(c.fmt!=='ue'){
  status.textContent='Legacy study   /   21 joints   /   estimated ball orientation'
  return null
 }
 const selected=+$('focus').value
 const stride=7+364*c.cast, offset=7+364*(selected>=0&&selected<c.cast?selected:0),a=primary.a
 const k=stride*f+offset, j=k+357
 const prev=Math.max(0,f-2),next=Math.min(c.n-1,f+2)
 const v=vec().fromArray(a,stride*next+offset).sub(vec().fromArray(a,stride*prev+offset)).multiplyScalar(60/(next-prev))
 const support=[a[j+1]?'L':'',a[j+2]?'R':''].filter(Boolean).join(' + ')||'–'
 const take=refs.take[a[j+3]]
 const info=[Math.hypot(v.x,v.y).toFixed(1)+' m/s','Plant '+support,'Physics '+Math.round(100*a[j])+'%']
 if(a[j+6]<.99)info.push('Balance '+Math.round(100*a[j+6])+'%')
 if(c.outcome)info.push(f<c.event?'Approach':c.outcome)
 if(take&&a[j+5]>.01)info.push((c.outcome?'Stride':take.title)+'  ·  F '+Math.round(a[j+4]))
 status.textContent=info.join('   /   ')
 return a.subarray(j,j+7)
}
function library(){
 const search=$('q').value.toLowerCase().trim().split(/\s+/),group=$('group').value
 const items=clips.filter(c=>(!group||c.group===group)&&search.every(s=>(c.id+' '+c.group+' '+c.name).toLowerCase().includes(s)))
 const list=$('list');list.replaceChildren();text('total',items.length+' CLIPS')
 let prev=''
 for(const c of items){
  if(prev!==c.group){
   prev=c.group
   const title=document.createElement('h3');title.textContent=prev;list.append(title)
  }
  const b=document.createElement('button'),id=document.createElement('small')
  id.textContent=c.id;b.append(id,c.name);b.id='clip'+c.id
  if(primary?.clip===c)b.className='on'
  b.onclick=async()=>{
   await load(c)
   if(matchMedia('(max-width:760px)').matches)$('title').closest('section').scrollIntoView({block:'start'})
  }
  list.append(b)
 }
 if(!items.length)list.append('No matching clips')
}
async function load(c,start=0,auto=true){
 const request=++seq
 ready=false;$('notice').hidden=$('error').hidden=true
 try{
 const old=$('other').value==='previous'
 $('other').options[0].disabled=!c.previous
 if(old&&!c.previous)$('other').value=c.direction?clips.find(x=>x.direction===c.direction&&x.movement!==c.movement).id:'RY002'
 const match=old&&c.previous?c.previous:clips.find(v=>v.id===$('other').value)
 $('linkReel').hidden=c.id!=='RY148'
 const [one,two]=await Promise.all([read(c),on('compare')?read(match):null])
 if(request!==seq)return
 primary=one;secondary=two
 frame=Math.min(c.n-1,Math.max(0,start||0));playing=auto
 if(c.fmt!=='ue'||secondary){
  $('track').setAttribute('aria-pressed','false')
 }
 $('track').hidden=c.fmt!=='ue'
 $('refPick').value='auto'
 $('receiver').hidden=!c.direction
 if(c.direction){
  $('direction').value=c.direction
  $('finish').value=c.movement
  text('meet','Contact · F '+c.event)
 }
 text('title',c.name);text('detail',c.id+'  /  '+c.group.toUpperCase())
 text('source',c.fmt==='ue'?'UE 5.9  /  51 JOINTS  /  60 FPS':'STUDY ARCHIVE  /  60 FPS')
 $('time').max=c.n-1
 $('marker').hidden=!c.event
 if(c.event)$('marker').style.left=(100*c.event/(c.n-1))+'%'
 $('focus').replaceChildren()
 const max=Math.max(c.cast,two?.clip.cast||0)
 if(max>1)opt('focus',-1,'All players')
 for(let i=0;i<max;i++)opt('focus',i,'Player '+(i+1))
 $('focus').hidden=max===1
 if(c.group==='Special teams'||c.group==='Game film'||c.group==='Exchanges')$('focus').value='0'
 document.querySelector('.on')?.classList.remove('on')
 $('clip'+c.id)?.classList.add('on')
 ready=dirty=true
 const anchor='#'+c.id+((two||!auto||on('track'))?'/'+Math.floor(frame):'')+(two?'/'+(two.clip.archived?'previous':two.clip.id):on('track')?'/source':'')
 history.replaceState(null,'',anchor)
 }catch(e){
  if(request!==seq)return
  checkForUpdate()
  // Never let an unavailable comparison disable the rest of the library.
  if(on('compare')){
   toggle('compare')
   $('comp').classList.remove('visible')
  }
  fail(e,()=>load(c,start,auto))
 }
}
function seek(n){if(ready){playing=false;frame=Math.min(primary.clip.n-1,Math.max(0,n));dirty=true}}
function camera(y=-1.17){yaw=y;pitch=.17;zoom=1;dirty=true}
function controls(){
 const click=(id,handler)=>$(id).onclick=handler
 click('track',()=>{
  if(!ready)return
  toggle('track')
  if(on('track')&&on('compare')){
   toggle('compare');$('comp').classList.remove('visible');secondary=null
  }
  history.replaceState(null,'','#'+primary.clip.id+'/'+Math.floor(frame)+(on('track')?'/source':''))
  dirty=true
 })
 $('refPick').onchange=()=>dirty=true
 click('compare',()=>{
  if(!ready)return
  toggle('compare')
  if(on('compare')&&primary.clip.previous)$('other').value='previous'
  if(on('compare')&&primary.clip.direction)
   $('other').value=clips.find(c=>c.direction===primary.clip.direction&&c.movement!==primary.clip.movement).id
  if(on('compare')&&$('other').value===primary.clip.id)$('other').value=clips[(clips.indexOf(primary.clip)+1)%clips.length].id
  $('comp').classList.toggle('visible',on('compare'))
  load(primary.clip,frame,playing)
 })
 $('other').onchange=()=>load(primary.clip,frame,playing)
 $('q').oninput=$('group').onchange=library
 $('time').oninput=()=>seek(+$('time').value)
 $('direction').onchange=$('finish').onchange=()=>{
  const next=clips.find(c=>c.direction===$('direction').value&&c.movement===$('finish').value)
  if(!next)return
  // Preserve the same tick across directions and ground / jump variants.
  if(on('compare')&&next.id===$('other').value)$('other').value=primary.clip.id
  load(next,frame,playing)
 }
 click('meet',()=>seek(primary.clip.event))
 click('trace',()=>{toggle('trace');dirty=true})
 $('opacity').oninput=$('focus').onchange=()=>dirty=true
 for(const id of ['repeat','mesh','rig','ball','pads'])click(id,()=>{
  toggle(id)
  if(!on('mesh')&&!on('rig'))toggle(id==='mesh'?'rig':'mesh')
  dirty=true
 })
 click('prev',()=>seek(Math.floor(frame)-1));click('next',()=>seek(Math.floor(frame)+1))
 click('play',()=>{if(!ready)return;if(frame>=primary.clip.n-1)frame=0;playing=!playing;dirty=true})
 click('grip',()=>{toggle('grip');zoom=1;dirty=true})
 click('side',()=>camera(-Math.PI/2));click('front',()=>camera(0));click('back',()=>camera(Math.PI));click('reset',()=>{$('grip').setAttribute('aria-pressed','false');camera()})
 click('share',async()=>{
  if(!ready)return
  seek(Math.floor(frame))
  history.replaceState(null,'','#'+frameLink())
  try{await navigator.clipboard.writeText(location.href);text('share','Link copied')}
  catch{prompt('Frame link',location.href)}
  setTimeout(()=>text('share','Copy frame link'),1800)
 })
 window.onhashchange=openLink
 window.onkeydown=e=>{
  if(['INPUT','SELECT'].includes(e.target.tagName))return
  const id={Space:'play',ArrowLeft:'prev',ArrowRight:'next'}[e.code]
  if(id){e.preventDefault();$(id).click()}
 }
 const field=$('field'),touch=new Map()
 const distance=()=>{const [a,b]=[...touch.values()];return Math.hypot(a.x-b.x,a.y-b.y)}
 const scale=k=>{zoom=T.MathUtils.clamp(zoom*k,.29,5);dirty=true}
 field.onpointerdown=e=>{touch.set(e.pointerId,e);field.setPointerCapture(e.pointerId)}
 field.onpointerup=field.onpointercancel=e=>touch.delete(e.pointerId)
 field.onpointermove=e=>{
  const a=touch.get(e.pointerId)
  if(!a)return
  const d=touch.size===2?distance():0
  touch.set(e.pointerId,e)
  if(d){scale(d/Math.max(distance(),1));return}
  yaw-=(e.x-a.x)*.009;pitch=T.MathUtils.clamp(pitch+(e.y-a.y)*.008,-.08,1.48);dirty=true
 }
 field.onwheel=e=>{e.preventDefault();scale(Math.exp(e.deltaY*.001))}
 new ResizeObserver(()=>dirty=true).observe(field)
}
let prevTime=0
function render(now){
 requestAnimationFrame(render)
 const dt=Math.min(.1,(now-prevTime)*.001);prevTime=now
 if(!ready||(!dirty&&!playing))return
 const c=primary.clip
 if(playing){
  frame+=dt*60*Number($('speed').value)
  if(frame>=c.n){if(on('repeat'))frame%=c.n;else{frame=c.n-1;playing=false}}
 }
 const f=Math.floor(frame)
 text('clock',(f/60).toFixed(2)+'s')
 text('play',playing?'Ⅱ':'▶')
 text('frame','F '+String(f).padStart(3,'0')+' / '+(c.n-1))
 $('time').value=f
 const tag=telemetry(c,f),tracking=on('track')
 const w=$('stage').clientWidth,h=$('stage').clientHeight,cols=secondary||tracking?2:1
 $('ref').hidden=$('refbar').hidden=!tracking
 $('hint').hidden=tracking
 if(tracking)referenceFrame(refs,c,f,tag,()=>dirty=true)
 if(dirty)renderer.setSize(w,h,false)
 renderer.setScissorTest(true)
 for(let i=0;i<(secondary?2:1);i++){
  const tape=i?secondary:primary
  // Preserve the actual catch/plant tick on older clips of equal length.
  const tick=i?Math.round(f*(tape.clip.n-1)/(c.n-1)):f
  const x=(tracking?1:i)*Math.floor(w/cols),width=Math.floor(w/cols)
  renderer.setViewport(x,0,width,h);renderer.setScissor(x,0,width,h)
  panels[i].draw(tape,tick,width,h)
  text(i||tracking?'right':'left',(tracking?'UE   ':secondary?.clip.archived?(i?'BEFORE   ':'NEW   '):i?'B   ':'A   ')+tape.clip.id+'    /    F '+String(tick).padStart(3,'0'))
 }
 if(cols===1)text('right','')
 dirty=false
}
async function openLink(){
 const [id,pos,b]=location.hash.slice(1).split('/')
 let item=clips.find(c=>c.id===id)
 const retired=id&&!item
 if(!item)item=clips.find(c=>id.startsWith('WR')&&c.direction)||clips[0]
 const match=b==='previous'&&item.previous?'previous':clips.find(c=>c.id===b&&c!==item)?.id
 $('other').value=match||'previous'
 $('track').setAttribute('aria-pressed',String(b==='source'&&item.fmt==='ue'))
 $('compare').setAttribute('aria-pressed',String(!!match))
 $('comp').classList.toggle('visible',!!match)
 if(!$('clip'+item.id)){$('q').value=$('group').value='';library()}
 await load(item,retired?0:Number(pos),retired||pos===undefined)
 if(primary?.clip!==item)return
 $('notice').hidden=!(retired||(b&&b!=='source'&&!match))
 text('notice',retired?'That clip was retired. Showing '+item.name+' instead.':'The linked comparison is unavailable.')
 // Scroll inside the library only. The library sits below playback on
 // phones, so scrollIntoView here would hide the top of the picture.
 const entry=$('clip'+item.id),list=$('list')
 if(entry)list.scrollTop=Math.max(0,entry.offsetTop-list.offsetTop-47)
}
async function main(){
 const {files}=await latest()
 if(reloading)return
 // ANGLE can intermittently lose the skinned draw on a multisampled
 // canvas when switching viewports. Use one depth sample per pixel and
 // downsample the canvas for smooth jersey edges on standard displays.
 renderer=new T.WebGLRenderer({antialias:false,canvas:$('field')})
 renderer.setPixelRatio(Math.min(Math.max(window.devicePixelRatio,1.25),1.65))
 ;[rig,clips,refs]=await Promise.all(['rig.json','index.json','sources.json'].map(async p=>
  JSON.parse(new TextDecoder().decode(await verified(p,files[p])))))
 kit=jersey();away=jersey(true);panels=[stage(),stage()]
 for(const g of new Set(clips.map(c=>c.group)))opt('group',g,g)
 for(const d of new Set(clips.map(c=>c.direction).filter(Boolean)))opt('direction',d,d)
 for(const m of new Set(clips.map(c=>c.movement).filter(Boolean)))opt('finish',m,m)
 opt('other','previous','Before rebuild · same motion')
 for(const c of clips)opt('other',c.id,c.id+' / '+c.name)
 library();controls()
 window.addEventListener('focus',checkForUpdate)
 document.addEventListener('visibilitychange',checkForUpdate)
 window.setInterval(checkForUpdate,30000)
 await openLink()
 requestAnimationFrame(render)
}
main().catch(fail)
