import * as T from 'three'
const unpack=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0))
export const vec=(...v)=>new T.Vector3(...v)
const palette=[0x0b9472,0xf5b325,0xf5b325,0xe7f0f3,0x16202b,0x18232b,0xd7dfe6,0x15252e,0x0b916b,0x1d2a3f,0xa4674d,0xe9eae3,0x313743,0xb5b9c0,0x15212a].map(c=>new T.Color(c))
function geometry(){
 const data=unpack(athlete.verts),v=new DataView(data.buffer),p=[],col=[],w=[],j=[]
 for(let i=0;i<data.length;i+=15){
  for(let k=0;k<3;k++)p.push(v.getInt16(i+k*2,true)/1000)
  const c=palette[data[i+14]]
  col.push(c.r,c.g,c.b)
  for(let k=0;k<4;k++){j.push(data[i+6+k]);w.push(data[i+10+k]/255)}
 }
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.Float32BufferAttribute(p,3))
 g.setAttribute('color',new T.Float32BufferAttribute(col,3))
 g.setAttribute('skinIndex',new T.Uint16BufferAttribute(j,4))
 g.setAttribute('skinWeight',new T.Float32BufferAttribute(w,4))
 g.setIndex(new T.BufferAttribute(new Uint32Array(unpack(athlete.index).buffer),1))
 g.computeVertexNormals()
 return g
}
const kit=geometry(),sphere=new T.SphereGeometry(1,18,12)
export function createPanel(){
 const scene=new T.Scene(),camera=new T.PerspectiveCamera(36,1,.02,90)
 scene.background=new T.Color(0x132229)
 scene.fog=new T.FogExp2(0x132229,.095)
 camera.up.set(0,0,1)
 function add(item){scene.add(item);return item}
 function marker(size,color,overlay=false){
  const m=add(new T.Mesh(sphere,new T.MeshBasicMaterial({color,depthTest:!overlay,transparent:overlay})))
  m.scale.setScalar(size);if(overlay)m.renderOrder=5
  return m
 }
 const player=add(new T.SkinnedMesh(kit,new T.MeshStandardMaterial({vertexColors:true,roughness:.61,side:T.DoubleSide})))
 player.frustumCulled=false
 const bones=athlete.bind.map(pos=>{const b=new T.Bone(); b.position.fromArray(pos);add(b);b.updateMatrixWorld();return b})
 player.bind(new T.Skeleton(bones))
 const light=add(new T.DirectionalLight(0xfff5df,2.4));light.position.set(3,4,6)
 add(new T.HemisphereLight(0xf0f8ff,0x759899,1.65)).position.set(0,0,1)
 add(new T.DirectionalLight(0xc9deff,2)).position.set(-4,-3,4)
 const field=add(new T.Mesh(new T.PlaneGeometry(60,60),new T.MeshBasicMaterial({color:0x193734})))
 field.position.z=-.01
 const grid=add(new T.GridHelper(60,60,0x568572,0x30534e));grid.rotation.x=Math.PI/2
 const shadow=add(new T.Mesh(new T.CircleGeometry(.58,48),new T.MeshBasicMaterial({transparent:true,opacity:.34,color:0x010907})))
 shadow.scale.y=.62
 const ball=add(new T.Mesh(sphere,new T.MeshStandardMaterial({color:0xd86934})))
 ball.scale.set(.145,.09,.09)
 for(const x of [-.63,.63]){
  const band=new T.Mesh(new T.TorusGeometry(.775,.048,6,32),new T.MeshBasicMaterial({color:0xfff9ed}))
  band.rotation.y=Math.PI/2;band.position.x=x;ball.add(band)
 }
 const dots=parents.map((a,i)=>marker(i===0?.042:.024,i===21||i===22?0xffbd50:0xeaffae,true))
 const wire=add(new T.LineSegments(new T.BufferGeometry(),new T.LineBasicMaterial({color:0xb7ea74,depthTest:false,transparent:true})))
 wire.renderOrder=4
 const trail=add(new T.Line(new T.BufferGeometry(),new T.LineBasicMaterial({color:0xff9a51})))
 const feet=[19,20,23,24].map(()=>marker(.034,0xbafa7f,true))
 const center=marker(.049,0x5ce6ff,true)
 return {scene,camera,player,bones,shadow,ball,wire,trail,dots,feet,center}
}
