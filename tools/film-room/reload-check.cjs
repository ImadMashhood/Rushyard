// Regression test for keeping an old tab open while the rig or clips are rebuilt.
const {chromium}=require('playwright-core')
const assert=require('node:assert/strict')
const url=process.env.FILM_URL||'http://127.0.0.1:8764/'
;(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME||'/usr/bin/google-chrome',args:['--enable-unsafe-swiftshader']})
 try{
  const page=await browser.newPage({viewport:{width:1013,height:863}})
  const errors=[]
  page.on('pageerror',err=>errors.push(err.message))
  page.setDefaultTimeout(12000)
  const revision=(await (await page.request.get(url+'revision.json')).json()).revision
  const waitForFrame=(id,f)=>page.waitForFunction(([key,tick])=>
   document.querySelector('#badges')?.innerText.includes(key)&&Number(document.querySelector('#time').value)===tick,
   [id,f])
  // Reproduce a tab that sees a new published revision after it has loaded.
  let old=true
  await page.route('**/revision.json',async route=>{
   const data=await (await route.fetch()).json()
   if(old)data.revision='prior'
   await route.fulfill({json:data})
  })
  await page.route(url,async route=>{
   const response=await route.fetch()
   await route.fulfill({response,body:(await response.text()).replace('data-revision="'+revision+'"','data-revision="prior"')})
  })
  await page.goto(url+'#WR003/37')
  await waitForFrame('WR003',37)
  old=false
  await page.evaluate(()=>window.dispatchEvent(new Event('focus')))
  await page.waitForURL(u=>u.searchParams.get('v')===revision&&u.hash==='#WR003/37')
  await waitForFrame('WR003',37)
  assert.match(await page.textContent('#title'),/Jumping/)
  // The frame count is identical across catches. A size check alone
  // cannot tell a stale WR004 from WR003.
  let tries=0
  const wrongTake=await (await page.request.get(url+'clips/WR004.bin')).body()
  await page.route('**/clips/WR005.bin*',route=>{
   if(!tries++)return route.fulfill({body:wrongTake})
   return route.continue()
  })
  await page.evaluate(()=>location.hash='WR005/37')
  await waitForFrame('WR005',37)
  assert.equal(tries,2)
  await page.route('**/clips/WR006.bin*',route=>route.fulfill({body:Buffer.alloc(200)}))
  await page.evaluate(()=>location.hash='WR006/37')
  await page.waitForSelector('#error:visible')
  assert.match(await page.textContent('#error'),/WR006/)
  await page.unroute('**/clips/WR006.bin*')
  await page.click('#retry')
  await waitForFrame('WR006',37)
  await page.evaluate(()=>location.hash='WR350/37')
  await page.waitForSelector('#notice:visible')
  assert.match(await page.textContent('#notice'),/retired/)
  // Play every recording through the actual decoder, including study
  // data, the earlier skeleton, and source overlays.
  const clips=await (await page.request.get(url+'index.json')).json()
  for(const clip of clips){
   const f=clip.event||Math.floor(clip.n/2)
   const mode=clip.fmt==='study'?'':clip.previous?'/previous':'/source'
   await page.evaluate(hash=>location.hash=hash,clip.id+'/'+f+mode)
   await waitForFrame(clip.id,f)
   assert.equal(await page.isVisible('#error'),false,clip.id)
  }
  assert.deepEqual(errors,[])
  console.log('Passed live update, stale and broken recordings, recovery and all '+clips.length+' viewer selections')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exit(1)})
