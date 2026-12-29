// node tools/motion/test-field-tests.cjs [project root] [optional raw Unreal log]
const {chromium}=require('playwright-core'),assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),url=require('node:url');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME || '/usr/bin/google-chrome',headless:true});
 try {
  const root=path.resolve(process.argv[2]||'.'),errors=[];
  const page=await browser.newPage({viewport:{width:1366,height:940}});
  page.on('pageerror',e=>errors.push(e));
  await page.goto(url.pathToFileURL(path.join(root,'docs/field-tests.html')).href);
  const settle=()=>page.waitForFunction(()=>film.readyState>=2&&!film.seeking&&queued===null,null,{timeout:5000});
  await settle();
  assert.equal(await page.locator('#error').isVisible(),false);
  assert.equal(await page.locator('#title').innerText().then(s=>s.toLowerCase()),'wrap escape');
  assert.equal(await page.locator('#drills button').count(),12);
  const currentFrame=()=>page.evaluate(()=>Math.floor(film.currentTime*30));
  assert.equal(await currentFrame(),450);
  if(process.env.PREVIEW)await page.screenshot({path:process.env.PREVIEW,fullPage:true});
  const capture=await page.evaluate(()=>{
   const results=[];
   for(let i=0;i<864;i++){
    display(i);
    results.push(feet.map(o=>o.value));
   }
   return results;
  });
  if(process.argv[3]){
   const expected=fs.readFileSync(process.argv[3],'utf8').split(/\r?\n/).filter(t=>t.includes('LabSoles,'))
    .map(t=>t.split('LabSoles,')[1].split(',').map(Number)).filter(a=>a[0]>=7&&a[1]%2===0).map(a=>a.slice(2).map(x=>x.toFixed(1)));
   assert.deepEqual(capture,expected);
  }
  let count=0;
  for(let i=0;i<12;i++){
   await page.locator('#drills button').nth(i).click();await settle();
   assert.equal(await currentFrame(),i*72);
   const events=page.locator('#events button');
   for(let j=0;j<await events.count();j++){
    const row=events.nth(j);
    const tick=Number(await row.locator('time').first().textContent());
    await row.click();await settle();
    assert.equal(await currentFrame(),i*72+Math.ceil(tick/2));
    assert.equal(await row.getAttribute('aria-current'),'true');
    count++;
   }
   await page.keyboard.press('b');await settle();
   assert.equal(await currentFrame(),i*72+18);
  }
  await page.keyboard.press('ArrowRight');await settle();assert.equal(await currentFrame(),811);
  await page.keyboard.press('ArrowLeft');await settle();assert.equal(await currentFrame(),810);
  await page.locator('[data-rate=".25"]').click();assert.equal(await page.evaluate(()=>film.playbackRate),.25);
  await page.locator('[data-rate="1"]').click();
  for (const i of [0,11]){
   await page.evaluate(n=>seek(n*72+68),i);await settle();
   await page.keyboard.press('Space');
   await page.waitForFunction(n=>!film.paused&&current===n&&frame%72<15,i,{timeout:2500});
   await page.keyboard.press('Space');await settle();
   assert.equal(Math.floor((await currentFrame())/72),i);
  }
  for(const w of [1366,1240,1121,1000,936,900,700,480,370,320]){
   await page.setViewportSize({width:w,height:860});
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth && ['.deck','#drills','#readings','aside'].every(k=>document.querySelector(k).scrollWidth<=document.querySelector(k).clientWidth)),String(w));
  }
  assert.deepEqual(errors,[]);
  console.log('Verified 12 drills, '+count+' event jumps, 864 frames, stepping, slow playback, drill loops, and 320–1366 px layouts.');
 } finally {await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
