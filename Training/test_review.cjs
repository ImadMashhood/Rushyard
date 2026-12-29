// Exercise the actual browser UI against a disposable review database.
const { chromium } = require('playwright-core')
const assert = require('node:assert/strict')
const fs = require('node:fs'),
  os = require('node:os'),
  path = require('node:path')
const { spawn } = require('node:child_process')
async function main() {
  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'review-'))
  fs.symlinkSync(
    path.join(os.homedir(), '.local/share/breakaway-review/frames'),
    path.join(tmp, 'frames'),
  )
  const child = spawn(
    'python3',
    [
      '-u',
      '-c',
      `import review
review.initialize()
with review.ThreadingHTTPServer(("127.0.0.1", 0),review.Editor) as s:
 print(s.server_port)
 s.serve_forever()`,
    ],
    { cwd: __dirname, env: { ...process.env, BREAKAWAY_REVIEW_DIR: tmp } },
  )
  const port = await new Promise((resolve) =>
    child.stdout.once('data', (data) => resolve(Number(data))),
  )
  const browser = await chromium.launch({
    executablePath: process.env.CHROME || '/usr/bin/google-chrome',
    args: ['--disable-gpu'],
  })
  try {
    const page = await browser.newPage({
      viewport: { width: 390, height: 844 },
      hasTouch: true,
    })
    page.setDefaultTimeout(5000)
    const errors = []
    page.on('pageerror', (e) => {
      errors.push(e.message)
      console.log(e)
    })
    const url = 'http://127.0.0.1:' + port
    const code = fs.readFileSync(path.join(tmp, 'code'), 'utf8')
    const headers = { 'X-Review': '1', Authorization: 'Bearer ' + code }
    const req = page.request
    assert.equal(
      (
        await req.get(url + '/review/data', { headers: { 'X-Review': '1' } })
      ).status(),
      401,
    )
    assert.equal(
      (await req.get(url + '/review/frame/0/999', { headers })).status(),
      404,
    )
    assert.equal(
      (
        await req.post(url + '/review/edit', {
          headers,
          data: {
            clip: 0,
            frame: 2212,
            actor: 0,
            joint: 78,
            value: null,
            version: 0,
          },
        })
      ).status(),
      400,
    )
    await page.goto(url)
    await page.fill('#code', code)
    await page.click('#unlock button')
    await page.waitForFunction(() => image?.naturalWidth === 1024)
    const fits = async () =>
      assert.equal(
        await page.evaluate(
          () => document.documentElement.scrollWidth <= innerWidth,
        ),
        true,
      )
    await fits()
    await page.screenshot({ path: '/tmp/review-mobile.png', fullPage: true })
    await page.click('#quickNext')
    const first = await page.evaluate(() => key())
    await page.tap('#quickSave')
    await page.waitForFunction((k) => !busy && key() !== k, first)
    assert.equal(
      await page.evaluate((k) => edits[k]?.value?.state, first),
      'placed',
    )
    await page.tap('#quickUndo')
    await page.waitForFunction(
      (k) => !busy && key() === k && saved() === null,
      first,
    )
    await page.click('#space')
    await page.waitForFunction(() => image?.naturalWidth > 0)
    await page.evaluate(() => {
      const d = document.getElementById('depth')
      d.value = '12.3'
      d.dispatchEvent(new Event('input'))
    })
    await page.click('#save')
    await page.waitForFunction(() =>
      document.getElementById('saveState').innerText.startsWith('Saved'),
    )
    const id = await page.evaluate(() => key())
    await page.reload()
    await page.waitForFunction(() => image?.naturalWidth > 0)
    assert.equal(await page.evaluate((k) => edits[k].value.z, id), 12.3)
    const [clip, frame, actor, joint] = id.split('/').map(Number)
    assert.equal(
      (
        await req.post(url + '/review/edit', {
          headers,
          data: { clip, frame, actor, joint, value: null, version: 0 },
        })
      ).status(),
      409,
    )
    await page.click('#hide')
    await page.waitForFunction(() => !busy)
    assert.equal(await page.evaluate(() => saved().state), 'hidden')
    await page.click('#undo')
    await page.waitForFunction(() => !busy)
    assert.equal(await page.evaluate(() => saved().state), 'placed')
    await page.click('#restore')
    await page.waitForFunction(() => !busy)
    assert.equal(await page.evaluate(() => saved()), null)
    await page.selectOption('#clip', '6')
    await page.click('#event')
    await page.click('#space')
    await page.waitForFunction(() => image?.naturalWidth > 0)
    await fits()
    const box = await page.locator('canvas').boundingBox()
    await page.mouse.move(box.x + 18, box.y + 45)
    await page.mouse.down()
    await page.mouse.move(box.x + 104, box.y + 78)
    await page.mouse.up()
    assert.ok(await page.evaluate(() => cam.yaw > 0.6))
    await page.setViewportSize({ width: 1320, height: 870 })
    await page.click('#fit')
    await page.screenshot({ path: '/tmp/review-3d.png' })
    await page.click('#film')
    await page.click('#place')
    await page.locator('canvas').click({ position: { x: 400, y: 285 } })
    assert.equal(await page.evaluate(() => dirty?.state), 'placed')
    await page.click('#undo')
    await page.selectOption('#clip', '8')
    await page.waitForFunction(() => image?.naturalWidth === 1280)
    await page.click('#next')
    await page.click('#prev')
    await page.waitForFunction(() => image?.naturalWidth === 1280)
    await page.screenshot({ path: '/tmp/review-film.png' })
    await page.click('#play')
    await page.waitForFunction(() => fi > 0)
    await page.click('#play')
    await fits()
    assert.deepEqual(errors, [])
    console.log(
      'Editor access, 2D placement, 3D camera, depth persistence, undo, conflict protection, playback and mobile layout passed.',
    )
  } finally {
    await browser.close()
    child.kill()
    fs.rmSync(tmp, { recursive: true, force: true })
  }
}
main().catch((e) => {
  console.error(e)
  process.exitCode = 1
})
