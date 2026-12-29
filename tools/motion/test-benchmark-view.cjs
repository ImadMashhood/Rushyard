// Check all 95 step displays against the CSV from each capture.
const { chromium } = require('playwright-core')
const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const { pathToFileURL } = require('node:url')

async function check() {
  const root = path.resolve(__dirname,'../..')
  const b = await chromium.launch({executablePath:process.env.CHROME || '/usr/bin/google-chrome'})
  try {
    const p = await b.newPage({viewport:{width:1320,height:920}})
    const errors = []
    p.on('pageerror', err=>errors.push(err))
    await p.goto(pathToFileURL(root+'/docs/sprint-benchmark.html').href)
    if (process.argv[2]) await p.screenshot({path:process.argv[2],fullPage:true})
    for(const [index,suffix] of ['', '/Baseline'].entries()) {
      const dir = root+'/art/MotionLab/Benchmark'+suffix
      const expected = require(dir+'/result.json')
      const rows = fs.readFileSync(dir+'/step_errors.csv','utf8').trim().split(/\r?\n/).slice(1)
      await p.selectOption('#trial',{index})
      assert.equal(await p.textContent('#passed'),expected.frames_pass+' / '+expected.steps)
      const readings = await p.evaluate(()=>Array.from({length:95}, (_,i)=>{
        document.querySelector('#slide').value = i+48
        document.querySelector('#slide').dispatchEvent(new Event('input'))
        return Array.from(document.querySelectorAll('#values tr td:nth-child(2),#values tr td:nth-child(3)'), c=>c.textContent)
      }))
      assert.deepEqual(readings, rows.map(row=>row.split(',').slice(4).map(x=>(Number(x)*100).toFixed(1)+'%')))
      await p.click('#worst')
      const maxima = rows.map(row=>Math.max(...row.split(',').slice(4).map(Number)))
      assert.equal(+(await p.inputValue('#slide')),maxima.indexOf(Math.max(...maxima))+48)
    }
    for(const n of [16,16,32]) {
      await p.click('#side')
      assert.equal(await p.locator('#pose circle').count(),n)
    }
    for(const width of [1320,980,910,880,600,390,320]) {
      await p.setViewportSize({width,height:830})
      assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'Overflow at '+width)
    }
    assert.deepEqual(errors,[])
    console.log('95 steps × 16 points × 2 captures, worst step, side isolation and layout checks passed')
  } finally {
    await b.close()
  }
}
check().catch(err=>{console.error(err);process.exitCode=1})
