import * as T from 'three'
import {createPanel,vec} from './athlete.js'
const $=id=>document.getElementById(id)
const canvas=$('screen'),renderer=new T.WebGLRenderer({canvas,antialias:true})
renderer.setPixelRatio(Math.min(1.65,devicePixelRatio))
const p=createPanel()
const names=['Aggressive','Possession','Run after catch']
const angles=['Ahead','Front right','Right','Back right','Behind','Back left','Left','Front left']
const levels=['Scoop · 0.49 m','Waist · 0.97 m','Chest · 1.38 m','Face · 1.73 m','High · 2.13 m']
const feet=['Gather','Lead step','Open pivot']
const show={bones:false,feet:false,path:false}
let id=0,data,time=0,yaw,pitch,zoom,last=0,play=true,dirty=true
const row=f=>data.subarray((37+f)*163,(38+f)*163)
const jump=i=>{location.hash=String((i+360)%360+1)}
const seek=f=>{play=false;time=Math.max(-37,Math.min(44,f));dirty=true}
const toggle=()=>{play=!play;dirty=true}
const reset=()=>{yaw=1.12-Math.floor(id%120/15)*Math.PI/4;pitch=.12;zoom=1;dirty=true}
function button(name,fn,parent){
 const b=document.createElement('button'); b.textContent=name;b.onclick=fn;$(parent).append(b);return b
}
const pick=()=>jump(Math.floor(id/120)*120+15*$('angle').selectedIndex+3*$('height').selectedIndex+$('variation').selectedIndex)
for(const [key,options] of [['angle',angles],['height',levels],['variation',feet]]){
 options.forEach((s,i)=>$(key).add(new Option(s,i)));$(key).onchange=pick
}
names.forEach((s,i)=>{const b=button(s,()=>jump(i*120+id%120),'intent');b.innerHTML+=' <small> / 120</small>'})
for(const d of [7,0,1,6,-1,2,5,4,3]){
 if(d<0){$('angles').insertAdjacentHTML('beforeend','<span>WR</span>');continue}
 const b=button('↑↗→↘↓↙←↖'[d],()=>{$('angle').selectedIndex=d;pick()},'angles')
 b.dataset.n=d;b.title=angles[d];b.setAttribute('aria-label',angles[d])
}
function select(){
 const n=Number(location.hash.slice(1))-1
 id=Number.isInteger(n)&&n>=0&&n<360?n:13
 const intent=Math.floor(id/120),direction=Math.floor(id%120/15),level=Math.floor(id%15/3),v=id%3
 const changeAngle=$('angle').selectedIndex!==direction||!data
 $('angle').selectedIndex=direction;$('height').selectedIndex=level;$('variation').selectedIndex=v
 $('title').textContent=angles[direction]+' · '+levels[level].split(' ·')[0]+' · '+feet[v]
 $('num').value=id+1
 Array.from($('intent').children).forEach((b,i)=>b.setAttribute('aria-pressed',i===intent))
 document.querySelectorAll('#angles button').forEach(b=>b.setAttribute('aria-pressed',+b.dataset.n===direction))
 $('note').textContent=['Two feet gather under the hips.','The lead knee lifts through the reach.','The outside foot opens the hips early.'][v]+' '+['Watch the attack and landing.','Both arms wrap the ball as the receiver goes down.','The receiver tucks the ball and takes the next stride.'][intent]
 const packed=new Int16Array(Uint8Array.from(atob(bank[id]),c=>c.charCodeAt(0)).buffer)
 data=Float32Array.from(packed,(x,i)=>x/(i%163>=75&&i%163<159?32000:1000))
 p.trail.geometry.dispose()
 const path=[]
 for(let i=-16;i<=0;i++)path.push(vec().fromArray(row(i),159))
 p.trail.geometry=new T.BufferGeometry().setFromPoints(path)
 if(changeAngle)reset()
 if(play)time=-37
 dirty=true
}
function render(){
 const frame=Math.round(time),a=row(frame),pts=parents.map((_,j)=>vec().fromArray(a,j*3))
 const hip=pts[0],floor=hip.clone();floor.z=.008;p.shadow.position.copy(floor)
 const target=vec(hip.x,hip.y,.46+hip.z*.62)
 p.camera.aspect=canvas.clientWidth/canvas.clientHeight
 p.camera.position.copy(target).addScaledVector(vec(Math.cos(yaw)*Math.cos(pitch),Math.sin(yaw)*Math.cos(pitch),Math.sin(pitch)),zoom*Math.max(4.85,3.85/p.camera.aspect))
 p.camera.lookAt(target);p.camera.updateProjectionMatrix()
 p.bones.forEach((b,j)=>{b.position.copy(pts[j]);b.quaternion.fromArray(a,75+j*4).normalize()})
 p.ball.position.fromArray(a,159)
 const tangent=vec().fromArray(row(Math.min(0,frame+1)),159).sub(vec().fromArray(row(Math.max(-37,Math.min(-1,frame-1))),159))
 p.ball.quaternion.setFromUnitVectors(vec(1,0,0),tangent.normalize())
 p.ball.quaternion.slerp(p.bones[2].quaternion,T.MathUtils.smoothstep(frame,0,10))
 p.trail.visible=show.path
 const lines=[]
 p.dots.forEach((m,j)=>{m.visible=show.bones;m.position.copy(pts[j]);if(j)lines.push(pts[parents[j]],pts[j])})
 p.wire.visible=show.bones;p.center.visible=false
 if(show.bones){p.wire.geometry.setFromPoints(lines);p.wire.frustumCulled=false}
 p.feet.forEach((m,j)=>{m.visible=show.feet;m.position.copy(pts[[19,20,23,24][j]]);m.material.color.set(m.position.z<=.03?0xc5fa65:0x76928d)})
 const gap=[21,22].map(j=>Math.round(100*pts[j].distanceTo(p.ball.position)))
 $('stats').innerHTML='<span><b>'+names[Math.floor(id/120)]+'</b></span><span>Hands <b>'+gap.map(x=>x>200?'—':x).join(' / ')+' cm</b></span><span><b>'+(frame<0?'Approach':frame===0?'Contact':frame<=9?'Secure':'Finish')+'</b></span>'
 $('frame').textContent=(frame>0?'+':'')+frame+' f';$('time').value=frame;$('play').textContent=play?'Pause':'Play'
 renderer.render(p.scene,p.camera)
}
function tick(t){
 if(play){time+=Math.min(100,t-last)*.06*Number($('speed').value);if(time>44)time=-37;dirty=true}
 if(dirty){render();dirty=false}
 last=t;requestAnimationFrame(tick)
}
$('prev').onclick=()=>jump(id-1);$('next').onclick=()=>jump(id+1)
$('num').onchange=e=>jump(Math.max(0,Math.min(359,Math.round(+e.target.value)-1)))
$('play').onclick=toggle;$('back').onclick=()=>seek(Math.round(time)-1);$('step').onclick=()=>seek(Math.round(time)+1)
$('meet').onclick=()=>seek(0);$('time').oninput=e=>seek(+e.target.value)
$('alpha').oninput=e=>{const m=p.player.material;m.opacity=e.target.value/100;m.transparent=m.opacity<1;m.needsUpdate=true;dirty=true}
$('reset').onclick=reset
for(const k in show){$(k).setAttribute('aria-pressed',false);$(k).onclick=()=>{$(k).setAttribute('aria-pressed',show[k]=!show[k]);dirty=true}}
let drag
canvas.onpointerdown=e=>{drag=[e.clientX,e.clientY];canvas.setPointerCapture(e.pointerId)}
canvas.onlostpointercapture=()=>drag=null
canvas.onpointermove=e=>{if(drag){yaw-=(e.clientX-drag[0])*.008;pitch=T.MathUtils.clamp(pitch+.008*(e.clientY-drag[1]),-.1,1.45);drag=[e.clientX,e.clientY];dirty=true}}
canvas.onwheel=e=>{e.preventDefault();zoom=T.MathUtils.clamp(zoom*Math.exp(.001*e.deltaY),.5,2);dirty=true}
window.onkeydown=e=>{if(e.target.matches('select,input,button'))return
 if([' ','ArrowRight','ArrowLeft'].includes(e.key)){e.preventDefault();if(e.key===' ')toggle();else seek(Math.round(time)+(e.key==='ArrowRight'?1:-1))}}
function resize(){renderer.setSize(canvas.clientWidth,canvas.clientHeight,false);dirty=true}
window.onresize=resize;window.onhashchange=select;select();resize();requestAnimationFrame(tick)
