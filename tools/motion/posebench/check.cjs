// Walk the in-browser replay controls and decode all 30 takes.
const { chromium } = require('playwright-core')
const assert = require('node:assert/strict')
const {pathToFileURL} = require('node:url')
;(async () => {
  const browser = await chromium.launch({
    executablePath:process.env.CHROME || '/usr/bin/google-chrome',
    args:['--enable-unsafe-swiftshader']
  })
  try {
    const page = await browser.newPage({viewport:{width:1070,height:785}})
    const errors=[]
    page.on('pageerror',e=>errors.push(e.message))
    await page.goto(pathToFileURL(process.cwd()+'/docs/animation-lab.html').href)
    const report=await page.evaluate(async()=>{
      const byId=id=>document.getElementById(id)
      const wait=()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))
      let takes=0
      for (const button of document.querySelectorAll('nav button')) {
        button.click()
        for(const option of byId('right').options){
          const sel=byId('right')
          sel.value=option.value
          sel.dispatchEvent(new Event('change'))
          await wait()
          if(!/Hips/.test(byId('sr').textContent) || /NaN/.test(byId('sr').textContent))throw Error('bad readout')
          takes++
        }
      }
      for(const id of ['bones','feet','path','next','prev','meet'])byId(id).click()
      for(const f of [-51,74,0]){
        byId('track').value=f
        byId('track').dispatchEvent(new Event('input'))
        await wait()
        if(parseInt(byId('stamp').textContent)!==f)throw Error('frame mismatch')
      }
      return takes
    })
    assert.equal(report,30)
    await page.setViewportSize({width:390,height:830})
    await page.click('#play')
    await page.waitForFunction(()=>document.getElementById('stamp').textContent!=='0 f')
    assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth),390)
    assert.deepEqual(errors,[])
    console.log('30 comparisons loaded, timeline, playback and mobile sizing passed')
  } finally {await browser.close()}
})()
