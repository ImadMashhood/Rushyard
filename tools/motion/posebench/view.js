import {createPanel,vec} from './athlete.js'
import * as T from 'three'
const $=s=>document.getElementById(s), unpack=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0))
const drills=['Sprint stop','180° turn','Moving throw','Over shoulder','Possession','Juke + hit']
const titles=['Brake from a sprint','Plant and turn','Throw on the move','Over-the-shoulder catch','Secure the high lob','Glancing contact']
const events=['Brake','Pivot','Release','Catch','Catch','Impact']
const notes=['Watch the lead foot and the belt as the runner brakes.','The view reverses as the runner changes direction. Check the weight transfer as his speed passes through zero.','Watch the throwing hand at release while the quarterback rolls to the right.','The original uses a one-handed reach. The revised receiver opens to the incoming shoulder and raises both hands.','The revised receiver asks for a higher lob before release. Watch both gloves and the transition from flight to the protected knee drop.','The ball carrier cuts left into a glancing tackle. Compare the response with and without active physics.']
const labels=['A · Reference','B · Kimodo','C · Revised IK','D · Hybrid study','Live · Unreal + SOMA']
const canvas=$('screen'),renderer=new T.WebGLRenderer({canvas,antialias:true,alpha:false})
renderer.setPixelRatio(Math.min(devicePixelRatio,1.6))
const panels=['sl','sr'].map((stat,id)=>({
 ...createPanel(),stat:$(stat),sel:$(id?'right':'left')
}))
let drill=3,frame=0,playing=false,rate=.25,yaw,pitch,zoom,last=0,dirty=true
const show={bones:false,feet:true,path:true}
const arr=(i,n)=>i.buffer.subarray(n*163,n*163+163)
function reset(){
 yaw=[1.06,1,1.15,1.03,1.12,1.04][drill];pitch=.15;zoom=1;dirty=true
}
function change(){
 const msg=[]
 for(const p of panels){
   const idx=+p.sel.value,take=trials[drill][idx]
   p.clip={buffer:new Float32Array(unpack(take.frames).buffer),event:take.event}
   p.trail.geometry.dispose()
   const points=[]
   for(let i=take.event-(drill===2?0:18);i<=take.event+(drill===2?15:0);i++)
     points.push(vec().fromArray(arr(p.clip,i),159))
   p.trail.geometry=new T.BufferGeometry().setFromPoints(points)
   if(idx===1)msg.push('B is an offline body prediction. The recorded ball is independent of its hands.')
   if(idx===3)msg.push('D is an offline study. Select Live for the current game.')
 }
 $('alert').textContent=[...new Set(msg)].join(' ')
 dirty=true
}
function select(i){
 drill=i;frame=0;playing=false;reset();change()
 $('name').textContent=titles[i];$('meet').textContent=events[i]
 $('detail').textContent=notes[i]
 Array.from($('drills').children).forEach((b,j)=>b.setAttribute('aria-pressed',j===i))
}
function draw(p,side,width,height){
 const ix=p.clip.event+Math.round(frame),a=arr(p.clip,ix),pts=parents.map((_,j)=>vec().fromArray(a,j*3))
 const hip=pts[0],floor=hip.clone();floor.z=.008
 p.shadow.position.copy(floor);p.shadow.material.opacity=.42-Math.max(0,hip.z-.92)*.47
 const target=vec(hip.x,hip.y,.65+hip.z*.40)
 if(drill===4||drill===5)target.z=.31+hip.z*.77
 p.camera.aspect=width/height
 const dist=zoom*Math.max(4.7,3.15/p.camera.aspect)
 p.camera.position.copy(target).addScaledVector(vec(Math.cos(yaw)*Math.cos(pitch),Math.sin(yaw)*Math.cos(pitch),Math.sin(pitch)),dist)
 p.camera.lookAt(target);p.camera.updateProjectionMatrix()
 p.bones.forEach((b,j)=>{b.position.copy(pts[j]);b.quaternion.fromArray(a,75+j*4).normalize()})
 p.ball.position.fromArray(a,159)
 const flight=vec().fromArray(arr(p.clip,Math.min(150,ix+1)),159).sub(p.ball.position)
 if(flight.length()>.08)p.ball.quaternion.setFromUnitVectors(vec(1,0,0),flight.normalize())
 else p.ball.quaternion.copy(p.bones[2].quaternion)
 p.trail.visible=show.path&&drill>=2&&drill<=4
 const lines=[]
 p.dots.forEach((m,j)=>{m.visible=show.bones;m.position.copy(pts[j]);if(j)lines.push(pts[parents[j]],pts[j])})
 p.wire.visible=p.center.visible=show.bones
 if(show.bones){
   p.wire.geometry.setFromPoints(lines)
   p.wire.frustumCulled=false
   p.center.position.copy(hip).lerp(pts[2],.46)
 }
 const soles=[19,20,23,24]
 p.feet.forEach((m,j)=>{m.visible=show.feet;m.position.copy(pts[soles[j]]);m.material.color.set(m.position.z<=.03?0xc5fa65:0x76928d)})
 const distToChest=v=>{const axis=pts[3].clone().sub(hip),off=v.clone().sub(hip);return off.addScaledVector(axis,-T.MathUtils.clamp(off.dot(axis)/axis.lengthSq(),0,1)).length()}
 const clip=[21,22].some(j=>distToChest(pts[j])<.142)
 const gap=[21,22].map(j=>Math.round(100*pts[j].distanceTo(p.ball.position)))
 const speed=60*hip.distanceTo(vec().fromArray(arr(p.clip,Math.max(0,ix-1))))
 p.stat.innerHTML='<span>Hips <b>'+speed.toFixed(1)+' m/s</b></span><span>Palms <b>'+gap.map(g=>g>200?'—':g).join(' / ')+' cm</b></span><span>SOMA <b>'+Math.round(a[162]*100)+'%</b></span>'+(clip?'<span style="color:#ff806c">Check torso</span>':'')
 renderer.setViewport(side*width,0,width,height);renderer.setScissor(side*width,0,width,height)
 renderer.render(p.scene,p.camera)
}
function render(){
 const w=canvas.clientWidth,h=canvas.clientHeight
 renderer.setScissorTest(true)
 panels.forEach((p,i)=>draw(p,i,w/2,h))
 $('track').value=Math.round(frame)
 $('stamp').textContent=(frame>=.5?'+':'')+Math.round(frame)+' f'
 $('play').textContent=playing?'Pause':'Play'
}
function tick(time){
 if(playing){frame+=Math.min(100,time-last)*.06*rate;if(frame>74)frame=-51;dirty=true}
 last=time
 if(dirty){render();dirty=false}
 requestAnimationFrame(tick)
}
function seek(n){playing=false;frame=Math.max(-51,Math.min(74,n));dirty=true}
function step(d){seek(Math.round(frame)+d)}
function toggle(){playing=!playing; dirty=true}
function resize(){renderer.setSize(canvas.clientWidth,canvas.clientHeight,false);dirty=true}
for(const p of panels){
 labels.forEach((s,i)=>p.sel.add(new Option(s,i)))
 p.sel.onchange=change
}
$('right').value=4
drills.forEach((s,i)=>{const b=document.createElement('button');b.textContent=s;b.onclick=()=>select(i);$('drills').appendChild(b)})
$('play').onclick=toggle;$('prev').onclick=()=>step(-1);$('next').onclick=()=>step(1)
$('rate').onchange=e=>rate=+e.target.value
$('meet').onclick=()=>seek(0);$('track').oninput=e=>seek(+e.target.value)
$('reset').onclick=reset
$('alpha').oninput=e=>{for(const p of panels){
 const m=p.player.material;m.opacity=e.target.value/100;m.transparent=m.opacity<1;m.needsUpdate=true
}dirty=true}
for(const key in show){
 const b=$(key);b.setAttribute('aria-pressed',show[key])
 b.onclick=()=>{show[key]=!show[key];b.setAttribute('aria-pressed',show[key]);dirty=true}
}
let drag=null
canvas.onpointerdown=e=>{drag=[e.clientX,e.clientY];canvas.setPointerCapture(e.pointerId)}
canvas.onlostpointercapture=()=>drag=null
canvas.onpointermove=e=>{
 if(!drag)return
 yaw-=(e.clientX-drag[0])*.008;pitch=T.MathUtils.clamp(pitch+.008*(e.clientY-drag[1]),-.1,1.45)
 drag=[e.clientX,e.clientY];dirty=true
}
canvas.onwheel=e=>{e.preventDefault();zoom=T.MathUtils.clamp(zoom*Math.exp(.001*e.deltaY),.48,2.1);dirty=true}
window.onkeydown=e=>{
 if(e.target.matches('select,input'))return
 if([' ','ArrowRight','ArrowLeft'].includes(e.key)){
  e.preventDefault()
  if(e.key===' ')toggle();else step(e.key==='ArrowLeft'?-1:1)
 }
}
window.onresize=resize;resize();select(3);requestAnimationFrame(tick)
