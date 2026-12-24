// The checks of paintings_test.ps1: node paintings_test.mjs CHECKS.json. One line of JSON for each check
//
// Whose painting a shot shows, and in which colours, is worked out from the colour maps (assets/portraits/maps/v2), the
// frames (assets/portraits/cutin/frames.json) and the character's own palettes, with nothing of the port's: the painting
// is coloured, laid where the picture is on the screen, and compared with the shot where nothing else covers it.
import { readFileSync } from 'node:fs'
import { join } from 'node:path'

const job = JSON.parse(readFileSync(process.argv[2], 'utf8').replace(/^\uFEFF/, ''))
const maps = join(job.root, 'assets/portraits/maps/v2')
const frames = JSON.parse(readFileSync(join(job.root, 'assets/portraits/cutin/frames.json'), 'utf8'))
const shape = { hyper: 304.6 / 149.21, team: 0.881 }    // the pictures' height over their width (tools/c/cmd/paint_pack.c)

function bmp(file) {
  const b = readFileSync(file), at = b.readUInt32LE(10), w = b.readInt32LE(18), h = b.readInt32LE(22), bytes = b.readUInt16LE(28) / 8
  const pitch = (w * bytes + 3) & ~3
  return { w, h: Math.abs(h), get: (x, y) => { const i = at + (h > 0 ? h - 1 - y : y) * pitch + x * bytes; return [b[i + 2], b[i + 1], b[i]] }, b }
}
const shot = (run, n) => join(job.runs, run, `shot_${n}.bmp`)

// a fighter's painting in one of his colours (0 to 5); edits: the lines of a MVC2_SECTION_COLOURS file
const painted = new Map()
function painting(name, colour, edits) {
  const key = `${name} ${colour} ${edits ?? ''}`
  if (painted.has(key)) return painted.get(key)
  const j = JSON.parse(readFileSync(join(maps, `${name}.json`), 'utf8')), id = j.id.toUpperCase()
  const dat = readFileSync(join(job.disc, `PL${id}_DAT.BIN`)), from = dat.readUInt32LE(8) + 256 * colour
  const rgb = v => [(v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17]
  const pal = Array.from({ length: 256 }, (_, i) => rgb(dat.readUInt16LE(from + 2 * (i & 127))))
  let lut = readFileSync(join(maps, `${name}.lut`))
  if (edits) {
    lut = readFileSync(join(maps, `${name}.sections.lut`))
    const s = readFileSync(join(job.root, `assets/sections/pl${id.toLowerCase()}.sec`)), n = s[5]
    const names = Array.from({ length: n }, (_, i) => s.toString('latin1', 8 + 16 * i, 24 + 16 * i).replace(/\0.*/, ''))
    for (let k = 0; k < s[6]; k++) {
      const section = names[s[8 + 16 * n + 2 * k] - 1], slot = s[9 + 16 * n + 2 * k]
      pal[16 + k] = pal[slot]
      for (const line of readFileSync(edits, 'utf8').split('\n')) {
        const [who, c, what, ...set] = line.trim().split(/\s+/)
        const own = who === id && +c === colour && what === section && set.find(v => parseInt(v, 16) === slot)
        if (own) pal[16 + k] = rgb(parseInt(own.split('=')[1], 16))
      }
    }
  }
  const [left, top, w, h] = j.crop
  const at = (x, y) => {        // null where the painting does not cover it whole
    x = Math.floor(x) - left, y = Math.floor(y) - top
    const i = 4 * (y * w + x)
    if (x < 0 || y < 0 || x >= w || y >= h || lut[i + 3] !== 255) return null
    const p = pal[lut[i]], q = pal[lut[i + 1]], t = lut[i + 2]
    return [0, 1, 2].map(c => ((255 - t) * p[c] + t * q[c]) / 255)
  }
  painted.set(key, at)
  return at
}

// the share of a picture's pixels that are the painting's: at is its box on the screen [x, y, width], left: player 1's
function share(im, art, frame, kind, at, left, step) {
  const [fx, fy, fw] = frame, [x0, y0, w] = at, h = w * shape[kind], d = fw / w
  let n = 0, good = 0
  for (let y = Math.max(0, Math.ceil(y0)); y < Math.min(im.h, y0 + h); y += step) {
    if (kind === 'hyper' && w > 200 && (y < 105 || y > 425)) continue     // the life bars and the gauges
    const t = (y + .5 - y0) / h
    for (let x = Math.max(0, Math.ceil(x0)); x < Math.min(im.w, x0 + w); x += step) {
      const s = (x + .5 - x0) / w, u = left ? 1 - s : s      // u 0 is the tip's side
      if (kind === 'hyper' ? u < .53 * Math.abs(t - .5) * 2 * .52 + .06 : Math.abs(t - .5) > .44 || Math.min(u, 1 - u) < .06 + .27 * Math.abs(t - .5) * 2) continue
      let sum = [0, 0, 0], k = 0
      for (let i = 0; i < 9; i++) {
        const c = art(fx + u * fw + ((i % 3) - 1) * d / 3, fy + t * fw * shape[kind] + (Math.floor(i / 3) - 1) * d / 3)
        if (!c) { k = 0; break }
        sum = sum.map((v, j) => v + c[j]), k++
      }
      if (!k) continue
      const p = im.get(x, y)
      n++
      good += Math.max(...p.map((v, c) => Math.abs(v - sum[c] / k))) <= 40
    }
  }
  return n > 40 ? good / n : 0
}

// the picture found near where it should be, then measured
function fit(im, art, frame, kind, at, left) {
  let best = [share(im, art, frame, kind, at, left, 5), at]
  for (const d of [8, 4, 2, 1, .5]) {
    for (let moved = true, turns = 0; moved && turns < 12; turns++) {
      moved = false
      for (const go of [[d, 0, 0], [-d, 0, 0], [0, d, 0], [0, -d, 0], [-d / 2, -d, d], [d / 2, d, -d]]) {
        const next = best[1].map((v, i) => v + go[i]), s = share(im, art, frame, kind, next, left, d > 2 ? 5 : 3)
        if (s > best[0]) best = [s, next], moved = true
      }
    }
  }
  return [share(im, art, frame, kind, best[1], left, 1), best[1]]
}

const kinds = {
  // a picture of the shot is that fighter's painting in the colour he wears: none of his other five fits it better, and
  // the one that differs most fits far worse (some of them are the same where the picture shows him); with edits, his
  // unedited colours fit far worse too
  shows(c) {
    const im = bmp(shot(c.a, c.frame)), frame = frames[c.kind][c.name]
    const [own, at] = fit(im, painting(c.name, c.colour, c.edits), frame, c.kind, c.at, c.left)
    const others = [0, 1, 2, 3, 4, 5].filter(k => k !== c.colour).map(k => share(im, painting(c.name, k), frame, c.kind, at, c.left, 1))
    const plain = c.edits ? share(im, painting(c.name, c.colour), frame, c.kind, at, c.left, 1) : 0
    const pc = v => `${(100 * v).toFixed(0)}%`
    return [own >= c.least && Math.max(...others) <= own && Math.min(...others) < own - .25 && plain < own - .25,
      `${c.what}: ${pc(own)} of its pixels are ${c.name}'s painting in colour ${c.colour}${c.edits ? ' with its edited sections, ' + pc(plain) + ' without them' : ''}; the other colours ${others.map(pc).join(', ')}`]
  },
  same(c) {
    const bad = c.frames.filter(n => !bmp(shot(c.a, n)).b.equals(bmp(shot(c.b, n)).b))
    return [bad.length === 0, `${c.a} and ${c.b}: ${bad.length ? 'other pictures at ' + bad : c.frames.length + ' shots the same'}`]
  },
  log(c) {
    // the fifth number is of the game's stack, whose leavings are the host's own
    const [a, b] = [c.a, c.b].map(r => readFileSync(join(job.runs, r, 'state.log'), 'utf8').split('\n')
      .filter(l => l && !l.startsWith('#')).map(l => l.split(' ').filter((v, i) => i !== 4).join(' ')))
    const n = a.findIndex((l, i) => l !== b[i])
    return [n < 0 && a.length === b.length && a.length >= c.least, `${c.a} and ${c.b}: ${n < 0 ? a.length + ' frames of state, the same' : 'the state is another from line ' + (n + 1)}`]
  },
  // the renderer is sent no more in the frames that show a picture than it is without paintings
  sent(c) {
    const [a, b] = [c.a, c.b].map(r => {
      const [head, ...rows] = readFileSync(join(job.runs, r, 'gpu.txt'), 'utf8').trim().split('\n').map(l => l.trim().split(/\s+/))
      return { kb: head.indexOf('up_kb'), ms: head.indexOf('end_ms'), rows: rows.filter(l => +l[0] >= c.from && +l[0] <= c.to) }
    })
    const more = a.rows.filter((l, i) => +l[a.kb] > +b.rows[i][b.kb]).length
    const top = r => Math.max(...r.rows.map(l => +l[r.ms])).toFixed(1), mean = r => (r.rows.reduce((s, l) => s + +l[r.ms], 0) / r.rows.length).toFixed(2)
    return [more === 0 && a.rows.length === b.rows.length && a.rows.length > 0, `frames ${c.from} to ${c.to}: ${more} send the GPU more with paintings`,
      `the renderer's time a frame, ${c.from} to ${c.to}: ${top(a)} ms at the most and ${mean(a)} on average with paintings, ${top(b)} and ${mean(b)} without`]
  },
}
for (const c of job.checks) {
  let r
  try { r = kinds[c.check](c) } catch (e) { r = [false, String(e.message)] }
  console.log(JSON.stringify({ check: c.check, ok: r[0], text: r[1], meta: r[2] ?? '' }))
}
