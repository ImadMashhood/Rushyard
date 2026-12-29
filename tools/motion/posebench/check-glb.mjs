import {GLTFLoader} from 'three/examples/jsm/loaders/GLTFLoader.js'
import {AnimationMixer,Vector3} from 'three'
import fs from 'node:fs'
import assert from 'node:assert/strict'
const file=fs.readFileSync('docs/ReceiverLibrary.glb')
const model=await new GLTFLoader().parseAsync(file.buffer.slice(file.byteOffset,file.byteOffset+file.byteLength),'')
const bank=JSON.parse(fs.readFileSync('docs/receivers.html','utf8').split('const bank=')[1].split(';')[0])
assert.equal(new Set(model.animations.map(a=>a.name)).size,360)
const mixer=new AnimationMixer(model.scene)
const mesh=model.scene.getObjectByName('Receiver')
const joints=mesh.skeleton.bones
assert.equal(joints.length,21)
let worst=0
for (const [i,clip] of model.animations.entries()){
 assert(clip.validate()&&clip.tracks.length===44)
 const data=Buffer.from(bank[i],'base64')
 const action=mixer.clipAction(clip).play()
 for(const frame of [0,25,37,58,80]){
   mixer.setTime(frame/60)
   model.scene.updateMatrixWorld(true)
   for(const [j,b] of [...joints,model.scene.getObjectByName('Football')].entries()){
     const start=(frame*163+(j===21?159:3*j))*2
     const goal=new Vector3(data.readInt16LE(start), data.readInt16LE(start+4), -data.readInt16LE(start+2)).multiplyScalar(.001)
     worst=Math.max(worst,b.getWorldPosition(new Vector3()).distanceTo(goal))
   }
 }
 action.stop()
 mixer.uncacheClip(clip)
}
console.log('Checked',model.animations.length,'animations, maximum position error in metres',worst)
assert(worst<.0001)
