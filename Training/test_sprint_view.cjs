// Open the same file users click, including the redirect and replay controls.
const { chromium } = require('playwright-core')
const assert = require('node:assert/strict')
const { pathToFileURL } = require('node:url')
const path = require('node:path')

async function test() {
  const browser = await chromium.launch({executablePath:process.env.CHROME || '/usr/bin/google-chrome',args:['--disable-gpu']})
  try {
    const page = await browser.newPage()
    const errors = []
    page.on('pageerror',e=>errors.push(e.message))
    const url = file => pathToFileURL(path.join(__dirname,file)).href
    await page.goto(url('sprint_view.html'),{waitUntil:'commit'})
    await page.waitForURL(url('runs/gen5-02/progress.html'),{timeout:5000})
    assert.match(await page.locator('#title').innerText(), /Gen 5/)
    assert.equal(await page.locator('#numbers b').count(),5)
    await page.waitForFunction(()=>Number(document.querySelector('#seek').value)>0,null,{timeout:3000})
    await page.getByRole('button',{name:'Pause'}).click()
    const slider=page.getByRole('slider')
    if(await page.locator('#clipMode').isVisible()){
      const n=await page.evaluate(()=>d.trainingClip.tracks[0].length-1)
      await slider.press('End')
      assert.equal(await slider.inputValue(),String(n))
      assert.equal(await page.locator('#stamp').innerText(),(n/30).toFixed(2)+' s')
      await page.locator('#clipMode').selectOption('test')
    }
    await slider.press('End')
    assert.equal(await page.locator('#stamp').innerText(),'5.00 s')
    for (const [width,height,expected] of [[390,844,740],[1280,800,370]]) {
      await page.setViewportSize({width,height})
      await page.waitForFunction(h=>document.querySelector('#field').height===h,expected,{timeout:2000})
      assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true)
      assert.equal(await slider.inputValue(),'150')
      assert.equal(await page.evaluate(()=>{
        const canvas=document.querySelector('#field')
        const context=canvas.getContext('2d')
        const ink=(x,y)=>context.getImageData(x,y,500,330).data.some((n,i)=>i%4===0 && n>140)
        return ink(0,0) && (canvas.width===500 ? ink(0,370) : ink(500,0))
      }),true)
    }
    await page.getByRole('button',{name:'Play'}).click()
    await page.waitForFunction(()=>Number(document.querySelector('#seek').value)<150,null,{timeout:3000})
    assert.deepEqual(errors,[])
    console.log(await page.locator('#message').innerText(), 'Replay OK on desktop and mobile')
    // Simulate a new attempt arriving while the last saved winner stays fixed.
    const source = require('node:fs').readFileSync(path.join(__dirname,'sprint_view.html'),'utf8').replace('setInterval(refresh,5000)','window.triggerUpdate=refresh;window.idle=()=>!pending')
    const data = await page.evaluate(()=>JSON.parse(JSON.stringify(d)))
    delete data.latestFrames
    delete data.trainingClip
    delete data.enduranceClip
    const first = data.round+1
    const best = data.bestRound
    const attempt = {after:data.after,before:data.before,level:data.level,frameRound:first}
    let offline=false
    await page.route('http://replay.test/**',route=>{
      const url = new URL(route.request().url())
      if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:source.replace('=DATA,','='+JSON.stringify(data)+',')})
      if(url.pathname==='/data.json')return offline?route.fulfill({status:503}):route.fulfill({json:data})
      if(url.pathname==='/attempt-'+first+'.json')return route.fulfill({json:attempt})
      return route.fulfill({status:404})
    })
    await page.goto('http://replay.test/')
    const selected=page.locator('#saved')
    const check=async round=>assert.match(await page.locator('#playing').innerText(),new RegExp('Showing round '+round+' ·'))
    await check(best)
    async function publish(){
      data.round++
      data.latestFrames=data.before
      data.history.push({...data.history.at(-1),round:data.round,level:data.level,advanced:false,replay:true})
      await page.evaluate(()=>window.triggerUpdate())
    }
    await publish()
    await check(first)
    await selected.selectOption('-2')
    await check(best)
    await publish()
    await check(best)
    await page.locator('#route button.active').click()
    await check(first+1)
    await page.locator('#rows button[data-round="'+first+'"]').click()
    await page.waitForFunction(r=>document.querySelector('#playing').textContent.startsWith('Showing round '+r+' ·'),first,{timeout:2000})
    await publish()
    await check(first)
    await page.locator('#route button.active').click()
    await check(first+2)
    await page.locator('#toggle').click()
    await publish()
    await check(first+2)
    assert.match(await page.locator('#liveRound').innerText(),new RegExp('Latest round '+(first+3)))
    await page.locator('#follow').click()
    await check(first+3)
    await page.waitForFunction(()=>window.idle())
    offline=true
    await publish()
    assert.match(await page.locator('#connection').innerText(),/Retrying/)
    await check(first+3)
    offline=false
    await page.evaluate(()=>window.dispatchEvent(new Event('online')))
    await page.waitForFunction(r=>document.querySelector('#playing').innerText.includes('round '+r+' ·'),first+4)
    await check(first+4)
    assert.match(await page.locator('#connection').innerText(),/Connected/)
    if(data.pace){
      assert.match(await page.locator('#rules').innerText(),/80 points/)
      for(const seconds of [3,5,8,10]){
        const track=Array.from({length:30*seconds+1},(_,i)=>data.before[i%151])
        data.trainingClip={tracks:[track,track],falls:[30*seconds-1,null]}
        await publish()
        await page.locator('#clipMode').selectOption('training')
        assert.equal(await slider.getAttribute('max'),String(30*seconds))
        assert.match(await page.locator('#finish').innerText(),/Standing fell at.*Flying stayed up/)
        await page.locator('#clipMode').selectOption('test')
        assert.equal(await slider.getAttribute('max'),'150')
      }
      data.enduranceClip={tracks:data.trainingClip.tracks,falls:[222,null],lanes:[4,8],up:7}
      data.endurance={required:true,up:7,passed:false,falls:[null,null,null,222,null,null,null,null],speed:5.35,round:data.round+1}
      await publish()
      await page.locator('#clipMode').selectOption('endurance')
      assert.equal(await slider.getAttribute('max'),'300')
      assert.match(await page.locator('#finish').innerText(),/Lane 4 fell at 7.40 s.*Lane 8 stayed up/)
      assert.match(await page.locator('#endurance').innerText(),/Blocked.*7.40 s/)
      assert.match(await page.locator('.legend').innerText(),/Saved model score/)
      await page.locator('#clipMode').selectOption('test')
      data.pace.poolVersion=2
      data.pace.launch=5.35
      data.pace.leaders={accuracy:{round:842,error:.322,up:8},balance:{round:745,drift:.47,up:8}}
      data.endurance={round:850,speed:5.36,up:7,score:73,error:.322,passed:false}
      data.history.at(-1).training_seconds=10
      await page.evaluate(()=>window.triggerUpdate())
      assert.match(await page.locator('#leaders').innerText(),/0.322 m.s error/)
      assert.match(await page.locator('#sessionLength').innerText(),/after 10 s/)
      assert.match(await page.locator('#endurance').innerText(),/7.8 upright.*Needs work/)
      await page.setViewportSize({width:390,height:844})
      assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
    }
    await page.goto(url('references/skills/Skeletons.html'))
    for(const width of [390,1280]){
      await page.setViewportSize({width,height:840})
      assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true)
      for(const id of [0,2,3,5,6,8]){
        if(width===390)await page.locator('#choose').selectOption(String(id))
        else await page.locator('#b'+id).click()
        if(await page.locator('#event').isVisible())await page.locator('#event').click()
        await page.locator('#next').click()
        assert.match(await page.locator('#tick').innerText(),/Frame [0-9]+/i)
        const visible=await page.evaluate(()=>document.querySelector('#view').getContext('2d').getImageData(0,0,1080,640).data.filter((n,i)=>i%4===1&&n>200).length)
        assert.ok(visible>500)
      }
    }
    assert.deepEqual(errors,[])
    console.log('Latest, retained, pinned history and Current navigation OK')
  } finally {await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1})
