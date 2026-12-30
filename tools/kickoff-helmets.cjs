// Render the existing Poly by Google helmet with Rushyard's club materials.
// See art/helmet-credit.txt. Chrome is only used as an offline WebGL driver.
const fs = require('node:fs')
const { chromium } = require('playwright-core')
const { buildSync } = require('esbuild')
const src = 'Unreal/Rushyard/Source/Rushyard/'
const sheet = 'Unreal/Rushyard/Content/League/Helmets.png'
const uniforms = fs.readFileSync(src+'SouthUniforms.h','utf8')
const kits = [...uniforms.matchAll(/\{("[A-F0-9]{6}"(?:,"[A-F0-9]{6}"){8})\}/gi)]
  .map(row=>JSON.parse('['+row[1]+']'))
if(kits.length!==16)throw Error('Expected 16 club palettes')

async function render() {
  const browser = await chromium.launch({executablePath:process.env.CHROME || '/usr/bin/google-chrome',
    args:['--enable-unsafe-swiftshader','--use-angle=swiftshader']})
  try {
    const page=await browser.newPage()
    const bundle=buildSync({stdin:{contents:`
      import * as THREE from 'three'
      import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js'
      import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js'
      window.libs={THREE,GLTFLoader,RoomEnvironment}
    `,resolveDir:process.cwd()},write:false,bundle:true})
    await page.addScriptTag({content:bundle.outputFiles[0].text})
    const png=await page.evaluate(async ({kits,source})=>{
      const {THREE:T,GLTFLoader,RoomEnvironment}=window.libs
      const scene=new T.Scene()
      const renderer=new T.WebGLRenderer({alpha:true,antialias:true})
      renderer.setSize(1024,768)
      renderer.toneMapping=T.ACESFilmicToneMapping
      renderer.toneMappingExposure=.78
      const lighting=new T.PMREMGenerator(renderer)
      scene.environment=lighting.fromScene(new RoomEnvironment(),.035).texture
      scene.environmentIntensity=1.05
      const gltf=await new GLTFLoader().parseAsync(Uint8Array.from(atob(source),c=>c.charCodeAt(0)).buffer,'')
      scene.add(gltf.scene)
      const camera=new T.OrthographicCamera(-143,143,107.25,-107.25,1,1800)
      camera.position.set(241,151,520)
      camera.lookAt(12,90,0)
      function light(p,c,power) {
        const sun=new T.DirectionalLight(c,power)
        sun.position.set(...p)
        scene.add(sun)
      }
      light([-5,7,6],0xfff5ea,1.65)
      light([3,3,-4],0xb4d9ff,3.9)
      light([-3,1,-1],0xffffff,2.1)
      gltf.scene.traverse(o=>{
        if(!o.isMesh)return
        o.geometry.computeVertexNormals()
        const trim=['Top_strip','Sweep'].includes(o.name)
        o.material=new T.MeshPhysicalMaterial({metalness:trim?.45:.12,roughness:trim?.27:.31,
          clearcoat:1,clearcoatRoughness:.2,side:T.DoubleSide})
      })
      const canvas=document.createElement('canvas')
      canvas.width=2048;canvas.height=1536
      const ctx=canvas.getContext('2d')
      ctx.imageSmoothingQuality='high'
      kits.forEach((kit,i)=>{
        const paint={main_helmet:kit[3],Sweep:kit[5],Top_strip:kit[1],Face_guard_holder:'F1F1EB'}
        gltf.scene.traverse(o=>{if(o.isMesh)o.material.color.set('#'+(paint[o.name]||'121824'))})
        renderer.render(scene,camera)
        ctx.drawImage(renderer.domElement,(i%4)*512,Math.floor(i/4)*384,512,384)
      })
      return canvas.toDataURL().split(',')[1]
    },{kits,source:fs.readFileSync('art/helmet.glb').toString('base64')})
    fs.writeFileSync(sheet,Buffer.from(png,'base64'))
  } finally { await browser.close() }
}
render().catch(e=>{console.error(e);process.exitCode=1})
