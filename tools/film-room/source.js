// Keep the original observation clock separate from the post-IK result.
const $=id=>document.getElementById(id)
const cache=new Map()
const view=new WeakMap()
let lastSource
const halt=[[0,5],[0,6],[5,6],[5,7],[7,9],[6,8],[8,10],[5,11],[6,12],[11,12],[11,13],[13,15],[15,20],[15,24],[12,14],[14,16],[16,21],[16,25]]
const native=[[0,3],[3,6],[3,12],[12,13],[13,14],[3,40],[40,41],[41,42],[12,40],[67,72],[0,67],[67,68],[68,69],[69,71],[0,72],[72,73],[73,74],[74,76]]
const cmu=[-1,0,1,2,3,2,2,5,6,7,8,9,10,0,0,13,14,15,16,17,18].map((p,i)=>[p,i]).slice(1)
function sample(r,c,f,tag){
 const mode=$('refPick').value
 if(mode!=='auto'){
  const t=mode==='qb'?r.passage[6]:r.take[mode]
  return [t,f/(c.n-1)*(t.frames.length-1),'Separate study · synced by duration']
 }
 if(c.id.startsWith('WR')){
  const index=Number(c.id.slice(2))-1,t=r.passage[r.catch[index]]
  const effect=r.mirror[index]?' · mirrored in game':''
  const rate=t.effectiveFps||t.fps
  const retime=Math.abs(rate-t.fps)>.05?' · replay at '+Number((rate/t.fps).toFixed(2))+'×':''
  const estimated=t.visibility==='visible'?'':'estimated '
  return [t,t.eventIndex+(f-c.event)*rate/60,'Aligned at '+estimated+'glove contact'+effect+retime]
 }
 if(r.gesture[c.id]){
  const t=r.gesture[c.id]
  const label=(c.cast>1?'Lead player · ':'')+(t.type||'Mapped to active gesture')
  return [t,(f-t.startAt)/(t.endAt-t.startAt)*(t.frames.length-1),label]
 }
 const t=tag&&r.take[tag[3]]
 if(c.id==='RY148'&&r.carrier?.[f]>0&&tag[3]>0)
  return [r.take[-9],r.carrier[f]-r.take[-9].first,'Ball carry · upper body synced to stride']
 if(t&&tag[5]>.005)
  return [t,tag[4]-t.first,t.take>0?'Combine · measured sprint':'GEM-X · '+t.title+' reference']
 return []
}
// One scale per recorded take. Re-fitting the crop on every frame can
// make an athlete appear to stand still as the knees compress.
function camera(t,i,edges){
 if(!view.has(t)){
  const indices=[...new Set(edges.flat())]
  const bounds=t.frames.map(a=>{
   const visible=indices.filter(j=>a[j]?.[2]>.22)
   if(!visible.length)return
   const x=visible.map(j=>a[j][0]),y=visible.map(j=>a[j][1])
   const l=Math.min(...x),r=Math.max(...x),b=Math.min(...y),u=Math.max(...y)
   return {x:(l+r)/2,y:(b+u)/2,w:r-l,h:u-b}
  })
  const reliable=bounds.filter(Boolean)
  if(!reliable.length){
   const w=t.width||1024,h=t.height||576
   reliable.push({x:w/2,y:h/2,w,h})
  }
  const width=Math.max(30,...reliable.map(b=>b.w)),height=Math.max(65,...reliable.map(b=>b.h))
  const mean=(rows,key)=>rows.reduce((sum,b)=>sum+b[key],0)/rows.length
  const crop=bounds.map((b,n)=>{
   const near=bounds.slice(Math.max(0,n-4),n+5).filter(Boolean)
   const rows=near.length?near:reliable
   return {x:mean(rows,'x'),y:mean(rows,'y'),w:width,h:height}
  })
  view.set(t,crop)
 }
 return view.get(t)[i]
}
function draw(canvas,t,i,repaint){
 const g=canvas.getContext('2d'),w=canvas.clientWidth,h=canvas.clientHeight
 const dpi=Math.min(2,window.devicePixelRatio)
 if(canvas.width!==Math.round(w*dpi)||canvas.height!==Math.round(h*dpi)){
  canvas.width=Math.round(w*dpi);canvas.height=Math.round(h*dpi)
 }
 g.setTransform(dpi,0,0,dpi,0,0)
 g.fillStyle='#0c151b';g.fillRect(0,0,w,h)
 if(!t){
  canvas.dataset.loaded=''
  g.textAlign='center';g.fillStyle='#9caeb9';g.font='600 13px Barlow'
  g.fillText('No tracked sample',w*.5,h*.5,w-12)
  return
 }
 const a=t.frames[i],edges=a.length===21?cmu:a.length<=26?halt:native
 const visible=[...new Set(edges.flat())].filter(j=>a[j]&&a[j][2]>.22)
 if(!visible.length&&!t.sheet)return
 const {x:cx,y:cy,w:bw,h:bh}=camera(t,i,edges)
 let unit=Math.min(w*.78/bw,Math.max(90,h-98)/bh)
 let overlay=true
 if(t.sheet){
  const src=t.sheet
  if(!cache.has(src)){
   if(cache.size>=3)cache.delete(cache.keys().next().value)
   const im=new Image()
   im.onload=im.onerror=repaint;im.src=src;cache.set(src,im)
  }
  const im=cache.get(src)
  const cols=t.cols||6,pixels=t.width||1024
  unit=Math.min(unit*.90,2.35*1024/pixels)
  if(im.naturalWidth){
   g.drawImage(im,i%cols*512,Math.floor(i/cols)*288,512,288,
     w/2-unit*cx,h/2-unit*cy,pixels*unit,(t.height||576)*unit)
   overlay=$('trace').getAttribute('aria-pressed')==='true'
   if(overlay){g.fillStyle='#06121b44';g.fillRect(0,0,w,h)}
  }
  canvas.dataset.loaded=im.naturalWidth?src:''
 }else{
  canvas.dataset.loaded=''
  g.strokeStyle='#202c32';g.lineWidth=1;g.beginPath()
  for(let k=w%40/2;k<w;k+=40){g.moveTo(k,0);g.lineTo(k,h)}
  for(let k=h%40/2;k<h;k+=40){g.moveTo(0,k);g.lineTo(w,k)}
  g.stroke()
 }
 const xy=j=>[w/2+unit*(a[j][0]-cx),h/2+unit*(a[j][1]-cy)]
 g.lineCap='round';g.lineJoin='round'
 if(overlay)for(const [p,q] of edges){
  if(!visible.includes(p)||!visible.includes(q))continue
  g.beginPath();g.moveTo(...xy(p));g.lineTo(...xy(q))
  g.strokeStyle='#04131b99';g.lineWidth=5;g.stroke()
  g.strokeStyle=Math.min(a[p][2],a[q][2])>.38?'#87ecff':'#efa565';g.lineWidth=2.4;g.stroke()
 }
 if(overlay)for(const j of visible){
  g.beginPath();g.arc(...xy(j),w<250?2.6:3.8,0,2*Math.PI)
  g.fillStyle=a[j][2]>.38?'#eeffff':'#ff9e54';g.fill()
  g.lineWidth=1.25;g.strokeStyle='#163647';g.stroke()
 }
 const grad=g.createLinearGradient(0,0,0,h)
 for(const [p,q] of [[0,.94],[.18,0],[.8,0],[1,.94]])grad.addColorStop(p,'rgba(5,14,19,'+q+')')
 g.fillStyle=grad;g.fillRect(0,0,w,h)
 g.fillStyle='#99e8fc';g.font='bold 11px monospace';g.textAlign='left'
 const label=t.video?'DVIDS '+t.video:t.clip||t.title||t.kind
 g.fillText((t.sheet?overlay?'FILM + TRACK':'FILM':t.clip?'MOCAP':'2D TRACK')+'  /  '+String(label).toUpperCase(),12,23,w-24)
}
export function referenceFrame(r,c,f,tag,repaint){
 const [t,raw,reason]=sample(r,c,f,tag)
 const i=t?Math.max(0,Math.min(t.frames.length-1,Math.round(raw))):0
 const id=t?.clip&&t.rate?Math.round(t.first+i*t.fps/t.rate):(t?.first||0)+i
 const edge=t&&(Math.round(raw)<0||Math.round(raw)>=t.frames.length)
 const outside=t&&Number.isFinite(t.fitEnd)&&id>t.fitEnd
 draw($('ref'),t,i,repaint)
 $('left').textContent=t?'REF  /  F '+id+(edge?'  ·  HOLD':outside?'  ·  STUDY':''):'NO SAMPLE'
 $('trace').hidden=!t?.sheet
 const title=t?.title||t?.source||(t?.kind==='catch'?'Receiver drill':'Throwing drill')
 const label=t?.video?'DVIDS '+t.video+' · ':t?.clip?'CMU '+t.clip+' · ':t?.take>0?'Take '+t.take+' · ':''
 const last=t?.last??(t?.first+t?.frames.length-1)
 $('take').textContent=t?label+title+' · '+t.first+'–'+last+' · '+Number(t.fps).toFixed(2)+' fps':''
 const attribution=t?.attribution|| (t?.take===-8?'FISUTV, CC BY 3.0 · cropped':t?.sheet?t.video?'DVIDS':'Army Football / DVIDS':'')
 const status=outside?'Tracking used through F '+t.fitEnd+' only':reason
 $('explain').textContent=t?[status,attribution].filter(Boolean).join(' · '):'Live pose or transition. Choose a separate study to compare.'
 $('explain').title=t?.notes||''
 $('credit').hidden=!t
 if(t)$('credit').href=t.url
 if(t!==lastSource){
  lastSource=t
  $('more').hidden=!(t?.notes||t?.partner||t?.support||Number.isFinite(t?.lowerObserved))
  $('more').open=false
  const observed=Number.isFinite(t?.lowerObserved)
   ?'Observed upper body '+Math.round(100*t.upperObserved)+'% · lower body '+Math.round(100*t.lowerObserved)+'%. Gaps use fitted poses.':''
  $('notes').textContent=[t?.notes,observed].filter(Boolean).join(' ')
  $('support').replaceChildren()
  for(const [role,entry] of [['Footwork',t?.support],['Partner',t?.partner]]){
   if(!entry?.url)continue
   const link=document.createElement('a')
   link.textContent=role+' · '+(entry.clip?'CMU '+entry.clip:'DVIDS '+entry.video)+' · F '+entry.first+'–'+entry.last+' ↗'
   link.href=entry.url;link.target='_blank';link.rel='noopener'
   $('support').append(link)
  }
 }
}
