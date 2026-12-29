'use strict'
const $ = (id) => document.getElementById(id),
  canvas = $('view'),
  ctx = canvas.getContext('2d')
const colors = ['#bafa78', '#7acaff'],
  amber = '#ffb149',
  clamp = (n, a, b) => Math.max(a, Math.min(b, n))
const names = {
  6: 'Agility',
  7: 'Ball handling',
  8: 'Physical contact',
  9: 'Tackling',
}
const edges = [
  [19, 18],
  [18, 17],
  [17, 0],
  [0, 1],
  [0, 2],
  [1, 3],
  [2, 4],
  [18, 5],
  [18, 6],
  [5, 7],
  [6, 8],
  [7, 9],
  [8, 10],
  [19, 11],
  [19, 12],
  [11, 13],
  [12, 14],
  [13, 15],
  [14, 16],
  [15, 24],
  [16, 25],
  [24, 20],
  [25, 21],
  [20, 22],
  [21, 23],
]
const codeKey = 'breakaway-review-code'
let code = sessionStorage.getItem(codeKey) || '',
  library,
  edits,
  issues = [],
  weak = new Map(),
  ci = 0,
  fi = 0,
  actor = 0,
  joint = 0,
  dirty = null,
  busy = false,
  undoStack = []
let w,
  h,
  space = false,
  tool = 'pan',
  placing = false,
  playing = false,
  timer = 0,
  drag = null,
  cam,
  points = [],
  image = null,
  loadId = 0
const images = new Map(),
  pressed = (id, b) => $(id).setAttribute('aria-pressed', String(b))
const clip = () => library.clips[ci],
  frame = () => clip().frames[fi],
  width = () => clip().width || 1280
const key = (a = actor, j = joint) => [ci, frame().t, a, j].join('/')
const pretty = (j) =>
  library.joints[j].replaceAll('_', ' ').replace(/^./, (c) => c.toUpperCase())
const saved = (k = key()) => edits[k]?.value
const say = (msg, bad = false) => {
  $('saveState').textContent = msg
  $('saveState').className = bad ? 'warn' : 'lime'
  $('quickMsg').textContent = msg
  $('quickMsg').className = bad ? 'warn' : 'lime'
}
async function request(path, body) {
  const headers = { 'X-Review': '1' }
  if (code) headers.Authorization = 'Bearer ' + code
  if (body) headers['Content-Type'] = 'application/json'
  const res = await fetch('/review/' + path, {
    headers,
    method: body ? 'POST' : 'GET',
    body: body ? JSON.stringify(body) : undefined,
  })
  if (res.status === 401) throw Error('Enter the review code for this server.')
  if (!res.ok) throw Error((await res.json()).error || 'Request failed')
  return path.startsWith('frame/') ? res.blob() : res.json()
}
function indexClips() {
  library.clips.forEach((c, i) => {
    $('clip').add(new Option('G' + c.gen + ' · ' + c.name, i))
    c.frames.forEach((f, n) =>
      f.poses.forEach((pose, a) =>
        pose.forEach(([x, y, q], j) => {
          const other = f.poses[1 - a]?.[j]
          const shared =
            other &&
            Math.min(q, other[2]) >= 0.4 &&
            Math.hypot(x - other[0], y - other[1]) < 4
          const k = [i, f.t, a, j].join('/')
          if (q < 0.4 || shared) {
            weak.set(k, shared ? 'Overlap' : 'Low')
            issues.push({ i, n, a, j, k })
          }
        }),
      ),
    )
    // Projected bone lengths give a rough depth magnitude. A single camera
    // cannot resolve the sign. Keep the original image coordinates exact.
    c.lengths = c.roles.map((_, a) =>
      edges.map(([u, v]) => {
        const lengths = []
        for (const f of c.frames) {
          const p = f.poses[a],
            l = p[u],
            r = p[v]
          if (Math.min(l[2], r[2]) >= 0.4)
            lengths.push(Math.hypot(l[0] - r[0], l[1] - r[1]))
        }
        lengths.sort((a, b) => a - b)
        return lengths[Math.floor(lengths.length * 0.85)] || 0
      }),
    )
  })
}
function pose(a, original = false) {
  const pts = frame().poses[a].map(([x, y, q], j) => ({ x, y, z: 0, q, j, a }))
  for (const [i, [u, v]] of edges.entries()) {
    const l = pts[u],
      r = pts[v],
      d = clip().lengths[a][i]
    const projected = (r.x - l.x) ** 2 + (r.y - l.y) ** 2
    const sign = library.joints[v].startsWith('right') ? -1 : 1
    r.z =
      l.z + sign * Math.min(d * 0.68, Math.sqrt(Math.max(0, d * d - projected)))
  }
  if (!original)
    for (const p of pts) {
      const edit =
        p.a === actor && p.j === joint && dirty ? dirty : saved(key(a, p.j))
      if (edit) Object.assign(p, edit)
    }
  return pts
}
const current = () => pose(actor)[joint]
function canLeave() {
  if (busy) return false
  if (dirty) {
    say('Confirm the joint or use Undo before moving on.', true)
    return false
  }
  return true
}
function select(a, j) {
  if ((a !== actor || j !== joint) && !canLeave()) return false
  pause()
  actor = a
  joint = j
  localStorage.setItem(
    'breakaway-position',
    JSON.stringify([ci, fi, actor, joint]),
  )
  placing = false
  say('')
  panel()
  draw()
  return true
}
function loadFrame(i, n) {
  const c = library.clips[i],
    f = c.frames[n]
  if (!f) return
  const id = i + '/' + f.t
  if (!images.has(id)) {
    images.set(
      id,
      request('frame/' + id)
        .then(async (blob) => {
          const url = URL.createObjectURL(blob),
            img = new Image()
          try {
            img.src = url
            await img.decode()
            return img
          } finally {
            URL.revokeObjectURL(url)
          }
        })
        .catch(() => {
          images.delete(id)
          return null
        }),
    )
    if (images.size > 16) images.delete(images.keys().next().value)
  }
  return images.get(id)
}
function show(i, n, a, j, auto = false) {
  if (!canLeave()) return
  const different = ci !== i || !cam
  if (!auto) pause()
  ci = i
  fi = n
  placing = false
  const c = clip(),
    f = frame()
  if (different) {
    $('actor').replaceChildren(...c.roles.map((r, a) => new Option(r, a)))
    $('generation').textContent = 'Gen ' + c.gen + ' / ' + names[c.gen]
    $('title').textContent = c.name
    $('clip').value = i
    $('source').textContent =
      c.source === 'combine'
        ? 'Football combine · Shuttle archive'
        : 'Army Football B-Roll 2 · Carmine Cocchia and Richard Odell, USMA via DVIDS. Use of DoD visual information does not imply DoD endorsement.'
    $('note').textContent = c.note
    $('seek').max = c.frames.length - 1
    $('event').hidden = !c.event
    $('event').textContent =
      c.source === 'combine' ? 'Plant' : c.gen === 7 ? 'Exchange' : 'Contact'
    $('depth').min = -width()
    $('depth').max = width()
  }
  const first = issues.find((x) => x.i === i && x.n === n && !saved(x.k))
  actor = a ?? first?.a ?? 0
  joint = j ?? first?.j ?? 19
  $('seek').value = n
  $('ticks').textContent =
    'F ' + f.t + '  ·  ' + (n + 1) + ' / ' + c.frames.length
  $('prev').disabled = n === 0
  $('next').disabled = n === c.frames.length - 1
  image = null
  say('')
  if (different) fit()
  else if (cam.follow) {
    const focus = bounds(false)
    cam.x = focus.x
    cam.y = focus.y
  }
  const id = ++loadId
  $('badge').textContent = 'Loading frame…'
  panel()
  draw()
  localStorage.setItem(
    'breakaway-position',
    JSON.stringify([ci, fi, actor, joint]),
  )
  loadFrame(ci, fi).then((img) => {
    if (id !== loadId) return
    image = img
    $('badge').textContent = img
      ? 'F ' +
        f.t +
        (c.event && f.t >= c.event[0] && f.t <= c.event[1]
          ? ' · ' + $('event').textContent
          : '')
      : 'Frame unavailable'
    draw()
    if (!playing) return
    if (!img) {
      pause()
      return
    }
    timer = setTimeout(
      () => show(ci, (fi + 1) % clip().frames.length, actor, joint, true),
      1000 / (c.fps * +$('rate').value),
    )
  })
  loadFrame(ci, fi + 1)
  loadFrame(ci, fi + 2)
}
function pause() {
  clearTimeout(timer)
  playing = false
  $('play').textContent = 'Play'
}
function step(delta) {
  show(ci, clamp(fi + delta, 0, clip().frames.length - 1), actor, joint)
}
function nextIssue() {
  if (!canLeave()) return
  const k = key(),
    here = issues.findIndex((it) => it.k === k)
  const start =
    here >= 0
      ? here + 1
      : issues.findIndex((it) => it.i > ci || (it.i === ci && it.n >= fi))
  const item = issues
    .slice(Math.max(0, start))
    .concat(issues.slice(0, Math.max(0, start)))
    .find((it) => !saved(it.k))
  if (!item) return say('All uncertain joints have been reviewed.')
  show(item.i, item.n, item.a, item.j)
  const pt = project(current())
  if (pt.x < 10 || pt.x > w - 10 || pt.y < 10 || pt.y > h - 10) {
    cam.dx += w / 2 - pt.x
    cam.dy += h / 2 - pt.y
    draw()
  }
}
function panel() {
  const c = clip(),
    f = frame(),
    p = current(),
    k = key(),
    marked = saved()
  $('actor').value = actor
  $('actor').style.color = colors[actor]
  $('joint').replaceChildren(
    ...library.joints.map(
      (_, j) =>
        new Option(
          (saved(key(actor, j)) ? '✓ ' : weak.has(key(actor, j)) ? '! ' : '') +
            pretty(j),
          j,
        ),
    ),
  )
  $('joint').value = joint
  $('selected').textContent = pretty(joint)
  $('quality').textContent = dirty
    ? 'Unsaved'
    : marked
      ? marked.state === 'hidden'
        ? 'Hidden'
        : 'Confirmed'
      : (weak.get(k) || 'Estimate') + ' · ' + Math.round(p.q * 100) + '%'
  $('quality').className = dirty || (!marked && weak.has(k)) ? 'warn' : 'lime'
  $('coords').textContent =
    'X ' +
    p.x.toFixed(1) +
    '   /   Y ' +
    p.y.toFixed(1) +
    (space ? '   /   Z ' + p.z.toFixed(1) : '') +
    '  ·  ' +
    c.roles[actor]
  $('depth').value = p.z
  $('z').textContent = p.z.toFixed(1)
  $('depthBox').hidden = !space
  $('mode').hidden = !space && !placing
  $('mode').textContent = placing
    ? 'Tap to place'
    : space
      ? 'Estimated depth'
      : ''
  $('orbit').hidden = !space
  for (const id of ['film', 'space', 'orbit', 'pan', 'place'])
    pressed(
      id,
      {
        film: !space,
        space,
        orbit: tool === 'orbit' && !placing,
        pan: tool === 'pan' && !placing,
        place: placing,
      }[id],
    )
  $('explain').textContent = placing
    ? 'Tap the correct location, then confirm.'
    : space
      ? 'Drag empty space to ' +
        tool +
        '. Drag a joint to edit it. Pinch or scroll to zoom. The film lies on the flat reference plane.'
      : 'Drag a joint to adjust it or pan on empty space. Pinch or scroll to zoom. Use Place joint for a missing point.'
  $('undo').disabled = busy || (!dirty && !undoStack.length)
  $('quickTitle').textContent =
    c.roles[actor] + ' · ' + pretty(joint) + ' · ' + $('quality').textContent
  $('quickTitle').className = $('quality').className
  $('quickUndo').disabled = $('undo').disabled
  $('quickSave').disabled = $('quickHide').disabled = busy
  $('quickNext').disabled = busy || !!dirty
  $('quickNext').textContent = !marked && weak.has(k) ? 'Skip →' : 'Flag →'
  $('restore').disabled = busy || !marked
  $('save').textContent = dirty ? 'Save correction' : 'Confirm joint'
  for (const id of ['save', 'place', 'hide', 'nextIssue', 'depth'])
    $(id).disabled = busy
  $('joints').replaceChildren()
  let remaining = 0
  f.poses.forEach((pose, a) =>
    pose.forEach((p, j) => {
      const id = key(a, j)
      if (!weak.has(id) || saved(id)) return
      remaining++
      const b = document.createElement('button')
      b.textContent = (c.roles.length > 1 ? c.roles[a] + ' · ' : '') + pretty(j)
      b.setAttribute('aria-pressed', a === actor && j === joint)
      b.onclick = () => select(a, j)
      $('joints').append(b)
    }),
  )
  $('issues').textContent = 'This frame · ' + remaining + ' left'
  if (!remaining) $('joints').textContent = 'No unresolved flags here.'
  const group = issues.filter((x) => x.i === ci),
    done = group.filter((x) => saved(x.k)).length
  $('summary').textContent = done + ' / ' + group.length + ' in clip'
  $('pending').textContent =
    issues.filter((x) => !saved(x.k)).length + ' total left'
  $('total').textContent =
    Object.values(edits).filter((x) => x.value).length + ' saved'
}
async function commit(value, undo = false) {
  if (busy) return
  pause()
  const id = key(),
    previous = saved() ?? null,
    record = {
      clip: ci,
      frame: frame().t,
      actor,
      joint,
      version: edits[id]?.version || 0,
      value,
    }
  busy = true
  placing = false
  panel()
  say('Saving…')
  try {
    edits[id] = await request('edit', record)
    if (undo) undoStack.pop()
    else undoStack.push({ ci, fi, actor, joint, previous })
    dirty = null
    say(
      undo
        ? 'Change undone.'
        : !value
          ? 'Original estimate restored.'
          : value.state === 'hidden'
            ? 'Saved as hidden.'
            : 'Saved · ' + pretty(joint) + ' · F ' + frame().t,
    )
    return true
  } catch (e) {
    say(e.message, true)
    return false
  } finally {
    busy = false
    panel()
    draw()
  }
}
function bounded(p, state = 'placed') {
  return {
    x: clamp(p.x, 0, width()),
    y: clamp(p.y, 0, (width() * 9) / 16),
    z: clamp(p.z, -width(), width()),
    state,
  }
}
function adjust(p) {
  dirty = bounded(p)
  say('Unsaved adjustment')
  panel()
  draw()
}
for (const id of ['quickHide', 'quickSave']) {
  $(id).onclick = async () => {
    const name = pretty(joint)
    if (
      await commit(bounded(current(), id === 'quickHide' ? 'hidden' : 'placed'))
    ) {
      nextIssue()
      if (issues.some((it) => !saved(it.k))) say('Saved · ' + name)
    }
  }
}
$('quickNext').onclick = nextIssue
$('quickUndo').onclick = () => $('undo').click()
$('save').onclick = () => commit(bounded(current()))
$('hide').onclick = () => commit(bounded(current(), 'hidden'))
$('undo').onclick = () => {
  if (dirty) {
    dirty = null
    say('Adjustment undone.')
    panel()
    draw()
    return
  }
  const item = undoStack.at(-1)
  if (!item || busy) return
  show(item.ci, item.fi, item.actor, item.joint)
  commit(item.previous, true)
}
$('restore').onclick = () => commit(null)
$('depth').oninput = () => {
  pause()
  adjust({ ...current(), z: +$('depth').value })
}
$('place').onclick = () => {
  pause()
  placing = !placing
  panel()
  draw()
}
$('nextIssue').onclick = nextIssue
$('clip').onchange = (e) => {
  const i = +e.target.value
  e.target.value = ci
  show(i, 0)
}
$('actor').onchange = (e) => {
  const a = +e.target.value
  e.target.value = actor
  select(a, joint)
}
$('joint').onchange = (e) => {
  const j = +e.target.value
  e.target.value = joint
  select(actor, j)
}
$('seek').oninput = (e) => {
  const n = +e.target.value
  e.target.value = fi
  show(ci, n, actor, joint)
}
$('prev').onclick = () => step(-1)
$('next').onclick = () => step(1)
$('event').onclick = () =>
  show(
    ci,
    clip().frames.findIndex((f) => f.t === clip().event[0]),
  )
$('play').onclick = () => {
  if (playing) return pause()
  if (!canLeave()) return
  playing = true
  $('play').textContent = 'Pause'
  show(ci, fi, actor, joint, true)
}
$('export').onclick = async () => {
  try {
    const data = await request('data')
    const records = Object.entries(data.edits)
      .filter(([, v]) => v.value)
      .map(([id, { version, value }]) => {
        const [i, t, a, j] = id.split('/').map(Number),
          c = data.clips[i],
          f = c.frames.find((f) => f.t === t)
        return {
          clip: c.name,
          source: c.source,
          frame: t,
          actor: c.roles[a],
          joint: data.joints[j],
          width: c.width || 1280,
          original: f.poses[a][j],
          version,
          ...value,
        }
      })
    const url = URL.createObjectURL(
      new Blob(
        [
          JSON.stringify(
            {
              coordinates:
                'X right, Y down in track units, Z toward source camera. Depth estimated or manually assigned.',
              records,
            },
            null,
            2,
          ),
        ],
        { type: 'application/json' },
      ),
    )
    const a = document.createElement('a')
    a.href = url
    a.download = 'breakaway-corrections.json'
    a.click()
    setTimeout(() => URL.revokeObjectURL(url), 5000)
  } catch (e) {
    say(e.message, true)
  }
}
// Orthographic camera. Rows are the screen-right, screen-down and depth axes.
// Inverting the first two rows moves the joint parallel to the camera plane.
function basis() {
  const c = Math.cos(cam.yaw),
    s = Math.sin(cam.yaw),
    u = Math.cos(cam.pitch),
    v = Math.sin(cam.pitch)
  return [
    [c, 0, s],
    [s * v, u, -c * v],
    [-s * u, v, c * u],
  ]
}
function project(p) {
  const axes = basis(),
    v = axes.map(([a, b, c]) => a * (p.x - cam.x) + b * (p.y - cam.y) + c * p.z)
  return {
    x: w / 2 + cam.dx + cam.scale * v[0],
    y: h / 2 + cam.dy + cam.scale * v[1],
    z: v[2],
  }
}
function moved(p, dx, dy) {
  const [r, d] = basis(),
    off = (i) => (r[i] * dx + d[i] * dy) / cam.scale
  return { x: p.x + off(0), y: p.y + off(1), z: p.z + off(2) }
}
function bounds(full) {
  const list = frame()
    .poses.flat()
    .filter((p) => p[2] >= 0.4)
  const size = width(),
    xs = list.map((p) => p[0]),
    ys = list.map((p) => p[1])
  const [l, r, t, b] =
    full || !list.length
      ? [0, size, 0, (size * 9) / 16]
      : [Math.min(...xs), Math.max(...xs), Math.min(...ys), Math.max(...ys)]
  return {
    x: (l + r) / 2,
    y: (t + b) / 2,
    dx: 0,
    dy: 0,
    scale:
      Math.min(
        w / Math.max(r - l, size * 0.09),
        h / Math.max(b - t, size * 0.09),
      ) * (full ? 1 : space ? 0.69 : 0.79),
  }
}
function fit(full = false) {
  cam = {
    ...bounds(full),
    yaw: space ? 0.55 : 0,
    pitch: space ? -0.14 : 0,
    follow: !full,
  }
  draw()
}
function zoom(f, x = w / 2, y = h / 2) {
  const start = cam.scale
  cam.scale = clamp(start * f, (0.16 * w) / width(), (30 * w) / width())
  const k = cam.scale / start
  cam.dx += (1 - k) * (x - w / 2 - cam.dx)
  cam.dy += (1 - k) * (y - h / 2 - cam.dy)
  draw()
}
function line(a, b, color, size) {
  ctx.beginPath()
  ctx.moveTo(a.x, a.y)
  ctx.lineTo(b.x, b.y)
  ctx.strokeStyle = color
  ctx.lineWidth = size
  ctx.stroke()
}
function point(p, r, color, ring = false) {
  ctx.beginPath()
  ctx.arc(p.x, p.y, r, 0, Math.PI * 2)
  if (ring) {
    ctx.strokeStyle = color
    ctx.lineWidth = 2
    ctx.stroke()
  } else {
    ctx.fillStyle = color
    ctx.fill()
  }
}
function draw() {
  if (!cam) return
  ctx.clearRect(0, 0, w, h)
  ctx.lineCap = 'round'
  if (space) {
    const span = width(),
      step = span / 15,
      y = (span * 9) / 16
    for (let i = -15; i <= 15; i++) {
      line(
        project({ x: 0, y, z: i * step }),
        project({ x: span, y, z: i * step }),
        '#243447',
        1,
      )
      line(
        project({ x: i * step, y, z: -span }),
        project({ x: i * step, y, z: span }),
        '#243447',
        1,
      )
    }
  }
  if (image && +$('imageAlpha').value) {
    const p = project({ x: 0, y: 0, z: 0 }),
      r = project({ x: width(), y: 0, z: 0 }),
      d = project({ x: 0, y: (width() * 9) / 16, z: 0 })
    ctx.save()
    ctx.globalAlpha = +$('imageAlpha').value / 100
    ctx.transform(r.x - p.x, r.y - p.y, d.x - p.x, d.y - p.y, p.x, p.y)
    ctx.drawImage(image, 0, 0, 1, 1)
    ctx.restore()
  }
  const alpha = +$('opacity').value / 100
  points = []
  const bones = []
  frame().poses.forEach((_, a) => {
    const list = pose(a).map((p) => {
      const screen = project(p),
        id = key(a, p.j),
        focus = a === actor && p.j === joint
      const dot = {
        ...screen,
        a,
        j: p.j,
        focus,
        hidden: p.state === 'hidden',
        flag: weak.has(id) && !p.state,
        col: colors[a],
        zero: p.q === 0 && !p.state,
      }
      if (focus || (!dot.hidden && !dot.zero)) points.push(dot)
      return dot
    })
    for (const [u, v] of [...edges, [5, 6], [11, 12], [15, 20], [16, 21]]) {
      const l = list[u],
        r = list[v]
      if (l.hidden || r.hidden || l.zero || r.zero) continue
      bones.push({ l, r, z: (l.z + r.z) / 2, small: v < 5 || v > 19 })
    }
  })
  if (alpha) {
    for (const { l, r, small } of bones.sort((a, b) => a.z - b.z)) {
      ctx.globalAlpha = alpha * (l.flag || r.flag ? 0.68 : 1)
      const wt = small ? 1.6 : 3.5
      line(l, r, '#071019bb', wt + 2.4)
      line(l, r, l.col, wt)
    }
    points.sort((a, b) => a.z - b.z)
    for (const p of points) {
      ctx.globalAlpha = alpha
      const r = p.focus ? 6 : p.flag ? 4.6 : p.j < 5 || p.j >= 20 ? 2.3 : 3.6
      point(p, r + 1.2, '#09111a')
      point(p, r, p.hidden ? '#7c8796' : p.flag || p.zero ? amber : p.col)
    }
    const selected = points.find((p) => p.focus)
    if (selected) {
      ctx.globalAlpha = alpha
      point(selected, 11, '#09111a', true)
      point(selected, 10, '#fff', true)
    }
    if (frame().ball) {
      const [x, y] = frame().ball,
        b = project({ x, y, z: 0 })
      ctx.save()
      ctx.translate(b.x, b.y)
      ctx.rotate(Math.PI / 4)
      ctx.fillStyle = '#ff9b46'
      ctx.fillRect(-5, -5, 10, 10)
      ctx.restore()
    }
  }
  ctx.globalAlpha = 1
  if (space) {
    const axes = basis(),
      p = { x: w - 40, y: h - 38 }
    ctx.font = 'bold 11px system-ui'
    for (let i = 0; i < 3; i++) {
      const col = ['#fd9b92', '#bafa78', '#83cbff'][i],
        end = { x: p.x + axes[0][i] * 24, y: p.y + axes[1][i] * 24 }
      line(p, end, col, 2)
      ctx.fillStyle = col
      ctx.fillText('XYZ'[i], end.x - 3, end.y - 4)
    }
  }
}
function resize() {
  const ratio = Math.min(devicePixelRatio || 1, 2),
    old = w
  w = canvas.clientWidth
  h = canvas.clientHeight
  canvas.width = Math.round(w * ratio)
  canvas.height = Math.round(h * ratio)
  ctx.scale(ratio, ratio)
  if (cam && old) cam.scale *= w / old
  draw()
}
const touches = new Map()
const xy = (e) => {
  const r = canvas.getBoundingClientRect()
  return { x: e.clientX - r.left, y: e.clientY - r.top }
}
const gap = () => {
  const [p, q] = [...touches.values()]
  return Math.max(1, Math.hypot(p.x - q.x, p.y - q.y))
}
canvas.onpointerdown = (e) => {
  if (busy) return
  pause()
  canvas.setPointerCapture(e.pointerId)
  const p = xy(e)
  touches.set(e.pointerId, p)
  if (touches.size > 1) {
    drag = { gap: gap() }
    return
  }
  if (placing) {
    const original = current(),
      where = project(original)
    placing = false
    adjust(moved(original, p.x - where.x, p.y - where.y))
    drag = null
    return
  }
  const dist = (q) => Math.hypot(p.x - q.x, p.y - q.y)
  const nearest = points
    .filter((q) => !q.hidden || q.focus)
    .sort((a, b) => dist(a) - dist(b))[0]
  if (
    nearest &&
    dist(nearest) < (e.pointerType === 'touch' ? 15 : 10) &&
    +$('opacity').value
  ) {
    if (!select(nearest.a, nearest.j)) return
    drag = { p, point: current() }
  } else drag = { p, start: { ...cam } }
}
canvas.onpointermove = (e) => {
  if (!touches.has(e.pointerId) || !drag) return
  const p = xy(e)
  touches.set(e.pointerId, p)
  if (drag.gap) {
    if (touches.size === 2) {
      const next = gap()
      zoom(next / drag.gap)
      drag.gap = next
    }
    return
  }
  const dx = p.x - drag.p.x,
    dy = p.y - drag.p.y
  if (drag.point) {
    if (Math.hypot(dx, dy) > 2 || dirty) adjust(moved(drag.point, dx, dy))
    return
  }
  if (space && tool === 'orbit') {
    cam.yaw = drag.start.yaw + dx * 0.009
    cam.pitch = clamp(drag.start.pitch + dy * 0.009, -1.56, 1.56)
  } else {
    cam.dx = drag.start.dx + dx
    cam.dy = drag.start.dy + dy
  }
  draw()
}
canvas.onpointerup =
  canvas.onpointercancel =
  canvas.onlostpointercapture =
    (e) => {
      touches.delete(e.pointerId)
      drag = null
    }
canvas.onwheel = (e) => {
  e.preventDefault()
  const p = xy(e)
  zoom(Math.exp(-e.deltaY * 0.0015), p.x, p.y)
}
function changeView(is3d) {
  pause()
  if (space !== is3d) {
    space = is3d
    tool = space ? 'orbit' : 'pan'
    placing = false
    $('imageAlpha').value =
      localStorage.getItem('breakaway-film-' + space) ?? (space ? 20 : 90)
    $('imageAlpha').oninput()
    fit()
    panel()
  }
}
$('film').onclick = () => changeView(false)
$('space').onclick = () => changeView(true)
for (const name of ['pan', 'orbit'])
  $(name).onclick = () => {
    tool = name
    placing = false
    panel()
  }
$('fit').onclick = () => fit()
$('reset').onclick = () => fit(true)
$('in').onclick = () => zoom(1.35)
$('out').onclick = () => zoom(1 / 1.35)
for (const id of ['opacity', 'imageAlpha']) {
  const storage = () =>
    id === 'opacity' ? 'breakaway-opacity' : 'breakaway-film-' + space
  $(id).value = localStorage.getItem(storage()) ?? $(id).value
  $(id).oninput = () => {
    $(id + 'Label').textContent = $(id).value + '%'
    localStorage.setItem(storage(), $(id).value)
    draw()
  }
  $(id).oninput()
}
document.onkeydown = (e) => {
  if (
    $('app').hidden ||
    e.target.matches('input,select') ||
    e.ctrlKey ||
    e.metaKey ||
    e.altKey
  )
    return
  if (e.key === 'ArrowLeft') step(-1)
  else if (e.key === 'ArrowRight') step(1)
  else if (e.key === ' ') $('play').click()
  else if (e.key.toLowerCase() === 'n') nextIssue()
  else if (e.key === 'Enter' && !e.target.matches('button')) $('save').click()
  else return
  e.preventDefault()
}
window.onbeforeunload = (e) => {
  if (dirty || busy) {
    e.preventDefault()
    e.returnValue = ''
  }
}
async function start() {
  try {
    library = await request('data')
  } catch (e) {
    $('login').hidden = false
    $('error').textContent =
      code || !e.message.includes('review code') ? e.message : ''
    return
  }
  sessionStorage.setItem(codeKey, code)
  $('login').hidden = true
  $('app').hidden = false
  edits = library.edits
  indexClips()
  resize()
  new ResizeObserver(resize).observe(canvas)
  let last
  try {
    last = JSON.parse(localStorage.getItem('breakaway-position'))
  } catch {}
  if (
    Array.isArray(last) &&
    library.clips[last[0]]?.frames[last[1]]?.poses[last[2]]?.[last[3]]
  )
    show(...last)
  else show(0, 0)
}
$('unlock').onsubmit = (e) => {
  e.preventDefault()
  code = $('code').value.trim()
  start()
}
start()
