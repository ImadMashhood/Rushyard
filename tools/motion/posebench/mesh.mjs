// Bake just the local athlete's bind mesh and four largest skin influences.
import {FBXLoader} from 'three/examples/jsm/loaders/FBXLoader.js'
import fs from 'node:fs'
import * as T from 'three'
T.TextureLoader.prototype.load=()=>new T.Texture()
// The full Film Room skeleton wears Houston's current explosive build.
// Preserve the body used for the older 21-joint comparison fixtures.
const file=process.argv.includes('--hands')?'art/pro/south/FieldAthletePro_0_2.fbx':'art/pro/FieldAthletePro.fbx'
let f=fs.readFileSync(file),model=new FBXLoader().parse(f.buffer,'')
model.updateMatrixWorld(true)

const m=model.getObjectByName('FieldAthlete'),geo=m.geometry
const rig=JSON.parse(fs.readFileSync('art/pro/FieldAthletePro.json'))
const names='Pelvis Lumbar Chest Neck Head ClavicleA ClavicleB BicepA BicepB ForeA ForeB HandA HandB ThighA ThighB ShinA ShinB ShoeA ShoeB ToeA ToeB'.split(' ')
if(process.argv.includes('--hands')){
  for(const side of ['A','B'])for(const digit of ['Thumb','Index','Middle','Ring','Pinky'])
    for(let k=1;k<=3;k++)names.push(digit+k+side)
}
const joints=m.skeleton.bones.map(b=>{
  let n=b.name
  if(n==='Base')return 0
  if(n.startsWith('Roll'))n='Fore'+n.slice(-1)
  while(!names.includes(n)) n=rig[n].parent
  return names.indexOf(n)
})
const verts=[],index=[],unique=new Map()
const {position,skinIndex,skinWeight}=geo.attributes
for(const group of geo.groups){
  for(let i=group.start;i<group.start+group.count;i++){
    const p=[position.getX(i),position.getY(i),position.getZ(i)].map(x=>Math.round(x*10))
    const a=Array.from(skinIndex.array.slice(4*i,4*i+4),v=>joints[v])
    const w=Array.from(skinWeight.array.slice(4*i,4*i+4),v=>Math.round(255*v))
    w[0]+=255-w.reduce((s,v)=>s+v,0)
    const row=[...p,...a,...w,group.materialIndex],key=row.join(',')
    if(!unique.has(key)){unique.set(key,verts.length);verts.push(row)}
    index.push(unique.get(key))
  }
}
const data=Buffer.alloc(15*verts.length)
verts.forEach((v,i)=>{
  for(let k=0;k<3;k++) data.writeInt16LE(v[k],15*i+2*k)
  for(let k=3;k<12;k++) data[15*i+k+3]=v[k]
})
fs.writeFileSync(process.argv[2], 'const athlete='+JSON.stringify({
    bind:names.map(n=>rig[n].xyz_cm.map(x=>x/100)),verts:data.toString('base64'),
    index:Buffer.from(new Uint32Array(index).buffer).toString('base64')
})+';\n')
