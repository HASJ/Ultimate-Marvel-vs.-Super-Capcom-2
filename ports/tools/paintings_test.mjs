// The checks of paintings_test.ps1: node paintings_test.mjs CHECKS.json. One line of JSON for each check
//
// Whose picture a shot shows, and in which colours, is worked out from the colour maps (assets/portraits/shout, or maps/v2
// for a fighter without a drawing and for the life bars), the frames (assets/portraits/cutin) and the character's own
// palettes, with nothing of the port's: the art is coloured, laid where the picture is on the screen, and compared with
// the shot where nothing else covers it.
import { existsSync, readFileSync } from 'node:fs'
import { join } from 'node:path'

const job = JSON.parse(readFileSync(process.argv[2], 'utf8').replace(/^\uFEFF/, ''))
const maps = join(job.root, 'assets/portraits/maps/v2'), shout = join(job.root, 'assets/portraits/shout')
const read = name => JSON.parse(readFileSync(join(job.root, 'assets/portraits', name), 'utf8'))
const calm = { ...read('cutin/frames.json'), life: read('cutin/life.json') }, loud = read('cutin/shout.json'), fixed = read('maps/fixed.json')
const drawn = name => existsSync(join(shout, `${name}.lut`))
const shape = { hyper: 304.6 / 149.21, team: 0.881, life: 1 }    // the pictures' height over their width (tools/c/cmd/paint_pack.c)
const flat = [[255, 0, 0], [0, 211, 0], [8, 8, 255]]             // behind a life bar's face, by the assist type

function bmp(file) {
  const b = readFileSync(file), at = b.readUInt32LE(10), w = b.readInt32LE(18), h = b.readInt32LE(22), bytes = b.readUInt16LE(28) / 8
  const pitch = (w * bytes + 3) & ~3
  return { w, h: Math.abs(h), get: (x, y) => { const i = at + (h > 0 ? h - 1 - y : y) * pitch + x * bytes; return [b[i + 2], b[i + 1], b[i]] }, b }
}
const shot = (run, n) => join(job.runs, run, `shot_${n}.bmp`)

// a fighter's art for a kind of picture in one of his colours (0 to 5): his drawing, or his painting; edits: the lines of
// a MVC2_SECTION_COLOURS file; assist: the type whose colour shows where a life bar's face does not cover
const painted = new Map()
function painting(name, kind, colour, edits, assist) {
  const folder = kind !== 'life' && drawn(name) ? shout : maps, key = `${name} ${folder} ${colour} ${edits ?? ''} ${assist ?? ''}`
  if (painted.has(key)) return painted.get(key)
  const j = JSON.parse(readFileSync(join(folder, `${name}.json`), 'utf8')), id = j.id.toUpperCase()
  const dat = readFileSync(join(job.disc, `PL${id}_DAT.BIN`)), from = dat.readUInt32LE(8) + 256 * colour
  const rgb = v => [(v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17]
  const pal = Array.from({ length: 256 }, (_, i) => rgb(dat.readUInt16LE(from + 2 * (i & 127))))
  let lut = readFileSync(join(folder, `${name}.lut`))
  if (edits) {
    lut = readFileSync(join(folder, `${name}.sections.lut`))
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
  for (const i in fixed) pal[i] = rgb(parseInt(fixed[i], 16))
  const [left, top, w, h] = j.crop
  const at = (x, y) => {        // null where the painting does not cover it whole
    x = Math.floor(x) - left, y = Math.floor(y) - top
    const i = 4 * (y * w + x), out = x < 0 || y < 0 || x >= w || y >= h
    if (assist !== undefined && (out || lut[i + 3] === 0)) return flat[assist]
    if (out || lut[i + 3] !== 255) return null
    const p = pal[lut[i]], q = pal[lut[i + 1]], t = lut[i + 2]
    const v = [0, 1, 2].map(c => ((255 - t) * p[c] + t * q[c]) / 255)
    v.fixed = lut[i] in fixed && lut[i + 1] in fixed
    return v
  }
  painted.set(key, at)
  return at
}

// the share of a picture's pixels that are the art's: at is its box on the screen [x, y, width], left: player 1's. fixedOnly:
// of those in a colour that no palette changes. reach: how far from its middle a life bar's face is looked at,
// in its width: the frame's window cuts it (Panel Break's nearest edge is at .34)
function share(im, art, frame, kind, at, left, step, { fixedOnly = false, reach = .4 } = {}) {
  const [fx, fy, fw, turned] = frame, [x0, y0, w] = at, h = w * shape[kind], d = fw / w
  const m = kind === 'life' ? Math.min(8, Math.max(3, Math.ceil(d))) : 3     // m by m samples a pixel: a small face takes many of the art's
  let n = 0, good = 0
  for (let y = Math.max(0, Math.ceil(y0)); y < Math.min(im.h, y0 + h); y += step) {
    if (kind === 'hyper' && w > im.w / 3 && (y < 105 * im.h / 480 || y > 425 * im.h / 480)) continue     // the life bars and the gauges
    const t = (y + .5 - y0) / h
    for (let x = Math.max(0, Math.ceil(x0 - w / 9)); x < Math.min(im.w, x0 + w * 1.1); x += step) {
      const s = (x + .5 - x0) / w
      let u = left ? 1 - s : s      // u 0 is the tip's side
      if (kind === 'life' ? (u - .5) ** 2 + (t - .5) ** 2 > reach * reach : u < 0 || u > 1 || kind === 'hyper' ? u < .53 * Math.abs(t - .5) * 2 * .52 + .06 : Math.abs(t - .5) > .44 || Math.min(u, 1 - u) < .06 + .27 * Math.abs(t - .5) * 2) continue
      if (turned) u = 1 - u
      let sum = [0, 0, 0], k = 0
      for (let i = 0; i < m * m; i++) {
        const c = art(fx + u * fw + ((i % m + .5) / m - .5) * d, fy + t * fw * shape[kind] + ((Math.floor(i / m) + .5) / m - .5) * d)
        if (!c || (fixedOnly && !c.fixed)) { k = 0; break }
        sum = sum.map((v, j) => v + c[j]), k++
      }
      if (!k) continue
      const p = im.get(x, y)
      n++
      good += Math.max(...p.map((v, c) => Math.abs(v - sum[c] / k))) <= 40
    }
  }
  return n > (fixedOnly ? 8 : 40) ? good / n : 0
}

// the picture found near where it should be, then measured
function fit(im, art, frame, kind, at, left, how) {
  const big = im.w / 640      // a shot of the GPU's view at its own size
  const coarse = kind === 'life' ? 2 : 5, fine = kind === 'life' ? 1 : 3      // a small face has too few pixels to skip many
  let best = [share(im, art, frame, kind, at, left, coarse, how), at]
  for (const d of [8, 4, 2, 1, .5].map(d => d * (kind === 'life' ? 1 : big))) {
    for (let moved = true, turns = 0; moved && turns < 12; turns++) {
      moved = false
      for (const go of [[d, 0, 0], [-d, 0, 0], [0, d, 0], [0, -d, 0], [-d / 2, -d, d], [d / 2, d, -d]]) {
        const next = best[1].map((v, i) => v + go[i]), s = share(im, art, frame, kind, next, left, d > 2 ? coarse : fine, how)
        if (s > best[0]) best = [s, next], moved = true
      }
    }
  }
  return [share(im, art, frame, kind, best[1], left, 1, how), best[1]]
}

// the pixels of two shots from row `top` on that differ by more than near in a channel, outside a box (or in it)
function apart(a, b, box, inside, near = 0, top = 0) {
  let n = 0
  for (let y = top; y < a.h; y++) for (let x = 0; x < a.w; x++) {
    if ((x >= box[0] && x < box[2] && y >= box[1] && y < box[3]) !== inside) continue
    const p = a.get(x, y), q = b.get(x, y)
    n += Math.max(Math.abs(p[0] - q[0]), Math.abs(p[1] - q[1]), Math.abs(p[2] - q[2])) > near
  }
  return n
}

const kinds = {
  // a picture of the shot is that fighter's art in the colour he wears: none of his other five fits it better, and the one
  // that differs most fits far worse (some of them are the same where the picture shows him); with edits, his unedited
  // colours fit far worse too; with mouth, the colours no palette changes are there as well
  shows(c) {
    const im = bmp(shot(c.a, c.frame)), big = im.w / 640, how = { reach: c.reach }
    const frame = (c.kind !== 'life' && drawn(c.name) ? loud : calm)[c.kind][c.name]
    const art = (k, edits) => painting(c.name, c.kind, k, edits, c.assist)
    const [own, at] = fit(im, art(c.colour, c.edits), frame, c.kind, c.at.map(v => v * big), c.left, how)
    const others = [0, 1, 2, 3, 4, 5].filter(k => k !== c.colour).map(k => share(im, art(k), frame, c.kind, at, c.left, 1, how))
    const plain = c.edits ? share(im, art(c.colour), frame, c.kind, at, c.left, 1, how) : 0
    const mouth = c.mouth && drawn(c.name) ? share(im, art(c.colour), frame, c.kind, at, c.left, 1, { ...how, fixedOnly: true }) : 1
    const pc = v => `${(100 * v).toFixed(0)}%`, what = c.kind !== 'life' && drawn(c.name) ? 'drawing' : 'painting'
    return [own >= c.least && Math.max(...others) <= own && Math.min(...others) < own - (c.apart ?? .25) && plain < own - (c.apart ?? .25) && mouth >= .6,
      `${c.what}: ${pc(own)} of its pixels are ${c.name}'s ${what} in colour ${c.colour}${c.edits ? ' with its edited sections, ' + pc(plain) + ' without them' : ''}; the other colours ${others.map(pc).join(', ')}${c.mouth && drawn(c.name) ? '; the fixed colours of the mouth ' + pc(mouth) : ''}`]
  },
  // below the life bars, whose faces differ too, the two runs differ in the box and nowhere else in the first frames, and
  // nowhere at all in the others (without)
  only(c) {
    const bad = [], none = []
    for (const n of c.frames) {
      const a = bmp(shot(c.a, n)), b = bmp(shot(c.b, n))
      if (apart(a, b, c.box, false, 0, 104)) bad.push(n)
      if (!apart(a, b, c.box, true, 0, 104)) none.push(n)
    }
    for (const n of c.without) if (apart(bmp(shot(c.a, n)), bmp(shot(c.b, n)), [0, 0, 0, 0], false, 0, 104)) bad.push(n)
    return [!bad.length && !none.length, `${c.what}: ${bad.length ? 'other pixels differ too at ' + bad : none.length ? 'nothing differs at ' + none : c.frames.length + ' shots of ' + c.a + ' differ from ' + c.b + ' in the picture alone, and the ' + c.without.length + ' before and after in nothing'}`]
  },
  // the pixels of the picture's arrow (arrow: boxes as in shows, player 2's) or inside a Classic life bar's frame, whose
  // corners are cut (frame: middle and half size), are the same in every shot, though others are not
  still(c) {
    const shots = c.frames.map(n => bmp(shot(c.a, n))), im = shots[0], big = im.w / 640, bad = []
    const inside = [
      ...(c.arrow ?? []).map(([x, y, w]) => { const h = w * shape.hyper; return (px, py) => {
        const u = (px - x) / w, t = Math.abs((py - y) / h - .5) * 2
        return u < .98 && t < .97 && u > .5 * t + .04 } }),
      ...(c.frame ?? []).map(([x, y, r]) => (px, py) => { const a = Math.abs(px - x), b = Math.abs(py - y); return a < r && b < r && a + b < 1.6 * r })]
    for (const s of shots.slice(1)) {
      let n = 0, all = 0
      for (let y = 0; y < im.h; y++) for (let x = 0; x < im.w; x++) {
        const p = im.get(x, y), q = s.get(x, y)
        if (p[0] === q[0] && p[1] === q[1] && p[2] === q[2]) continue
        all++
        n += inside.some(f => f((x + .5) / big, (y + .5) / big))
      }
      if (n || !all) bad.push(`${c.frames[shots.indexOf(s)]} (${n} pixels)`)
    }
    return [!bad.length, `${c.what}: ${bad.length ? 'another at ' + bad : 'the same in ' + shots.length + ' shots of ' + c.a}`]
  },
  // a --synctest run passed, on the DLL, and with the picture up
  synced(c) {
    const log = readFileSync(join(job.runs, c.a, 'cfg', 'mvc2.log'), 'utf8')
    const line = log.match(/SYNCTEST \w+.*/)?.[0].trim() ?? 'no result', dll = log.includes('patch_dll: activated'), up = /texture C99 is up/.test(log)
    return [/^SYNCTEST PASS .*mismatches=0/.test(line) && dll && up, `${c.a}: ${line}${dll ? '' : ', not on the DLL'}, the picture ${up ? 'up' : 'not up'}`]
  },
  // a replay's life bars went up with every face made
  early(c) {
    const log = readFileSync(join(job.runs, c.a, 'cfg', 'mvc2.log'), 'utf8')
    const up = [...log.matchAll(/texture (C9[A-F]) is up in frame \d+, its picture (made|not made yet)/g)]
    const late = up.filter(m => m[2] !== 'made').map(m => m[1]), all = new Set(up.map(m => m[1])).size === 6
    const open = log.includes('replay: opened')
    return [open && all && !late.length && !log.includes('was not ready'),
      `${c.a}: ${!open ? 'no replay was opened' : !all ? 'only ' + up.length + ' faces went up' : late.length ? 'not made when the life bars went up: ' + late.join(', ') : 'all six faces were made when the life bars went up'}`]
  },
  // two renderers' shots of a frame are the same picture, a few edges aside
  alike(c) {
    const a = bmp(shot(c.a, c.frame)), n = apart(a, bmp(shot(c.b, c.frame)), [0, 0, a.w, a.h], true, 48) / a.w / a.h
    return [n < c.most, `${c.what}: ${(100 * n).toFixed(1)}% of the pixels of ${c.a} and ${c.b} differ`]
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
