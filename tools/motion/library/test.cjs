const {chromium}=require('playwright-core'),assert=require('node:assert/strict'),path=require('node:path'),{pathToFileURL}=require('node:url');
(async()=>{
 const browser=await chromium.launch({executablePath:'/usr/bin/google-chrome',args:['--disable-gpu','--no-sandbox']});
 try{
  const p=await browser.newPage({viewport:{width:1366,height:840}});
  p.setDefaultTimeout(6000);
  const failures=[];
  p.on('pageerror',e=>{failures.push(e.message);console.log(e.message)});
  p.on('requestfailed',r=>{if(!r.url().includes('mp4'))failures.push(r.url())});
  await p.goto(process.env.LIBRARY_URL||pathToFileURL(path.resolve(__dirname,'../../../AnimationLibrary/index.html')).href);
  await p.waitForFunction(()=>movie.readyState>=2&&movie.currentTime>.25);
  await p.click('#play');
  await p.screenshot({path:'/tmp/motion-library.png'});
  await p.click('[data-id="14"]');await p.click('#bones');await p.waitForFunction(()=>track?.id==='14');
  await p.click('#events button:nth-child(3)');await p.screenshot({path:'/tmp/motion-rig.png'});
  assert.equal(await p.inputValue('#seek'),'34');
  await p.keyboard.press('ArrowRight');assert.equal(await p.inputValue('#seek'),'35');
  await p.click('nav button:nth-child(2)');await p.click('[data-id="runner2"]');
  await p.waitForFunction(()=>track?.id==='2-114');
  await p.selectOption('#attempt','2-169');await p.waitForFunction(()=>track?.id==='2-169');
  await p.setViewportSize({width:390,height:844});await p.screenshot({path:'/tmp/motion-phone.png'});
  assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth),390);
  await p.fill('#find','pressure');assert.equal(await p.locator('#list button').count(),1);
  await p.click('#list button');await p.click('#events button:nth-child(3)');await p.waitForFunction(()=>track?.id==='16');
  assert.equal(await p.inputValue('#seek'),'43');
  await p.fill('#find','');
  await p.evaluate(()=>play(false));
  for (const d of await p.evaluate(()=>catalog)){
    await p.evaluate(i=>choose(catalog.find(a=>a.id===i)),d.id);
    if(d.film){
      await p.evaluate(()=>mode(false,0));await p.waitForFunction(()=>movie.readyState>=2);
      const dur=await p.evaluate(()=>movie.duration);
      assert.ok(Math.abs(dur-d.frames/d.fps)<.04,d.id+': '+dur)
    }
    if(d.tracks){
      await p.evaluate(()=>mode(true,0));await p.waitForFunction(()=>track?.id===current.tracks);
      await p.evaluate(()=>{seek(lengthFrames()-1);draw()})
    }
  }
  assert.deepEqual(failures,[]);console.log('All 33 entries opened, film durations and motion playback checked.');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
