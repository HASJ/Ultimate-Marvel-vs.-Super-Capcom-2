// Palette maps of the whole painting (format.md, "Full-art maps").
//   node full.mjs SCRATCH full|v2|shout NAME[,NAME] [--check[=PIXELS] [--bust]]
// Reads full/NAME.json, v2/NAME.json or ../shout/NAME.json, writes the .lut beside it and the layers
// that tools/look.py draws to SCRATCH/look. --check also lists the patches that look misassigned, from
// PIXELS up (14 by default, 56 for shout); --bust lists those inside an approved bust too.
// `shout` maps the drawings in ../shout/art at their own sizes (format.md, "The shouting drawings").
import {readFileSync, writeFileSync, existsSync, mkdirSync, statSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {curveOf, materialAt, oklab, regionShapes, tone, weightsOf} from './seeded.mjs';

// sections.mjs takes the labelling from here; the maps are built only when this file is what node runs
const main = process.argv[1] && fileURLToPath(import.meta.url) === fileURLToPath(new URL('file:///' + process.argv[1].replaceAll('\\', '/')));
if (main) process.chdir(fileURLToPath(new URL('.', import.meta.url)));
const [scratch, dir, list, ...flags] = main ? process.argv.slice(2) : [];
if (main && (!scratch || !['full', 'v2', 'shout'].includes(dir) || !list)) throw Error('node full.mjs SCRATCH full|v2|shout NAME[,NAME] [--check[=PIXELS] [--bust]]');
const SHOUT = dir === 'shout', FOLDER = SHOUT ? '../shout' : dir;
const LOOK = scratch + '/look';
if (main) mkdirSync(LOOK, {recursive: true});

// Write a file only when its bytes change, retrying while another program holds it
export function save(path, bytes) {
  bytes = Buffer.from(bytes);
  if (existsSync(path) && readFileSync(path).equals(bytes)) return;
  for (let tries = 0; ; tries++) {
    try { writeFileSync(path, bytes); return; }
    catch (e) {
      if (tries >= 50 || !['UNKNOWN', 'EBUSY', 'EPERM', 'EACCES'].includes(e.code)) throw e;
      Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, 100);
    }
  }
}

// The disc and the sprite exporter: in this tree, or in the main one when this is a worktree without them
let tree;
function inTree(path) {
  if (existsSync('../../../' + path)) return '../../../' + path;
  tree ??= execFileSync('git', ['rev-parse', '--path-format=absolute', '--git-common-dir'], {encoding: 'utf8', windowsHide: true}).trim() + '/../';
  return tree + path;
}

// The painting as RGBA, decoded once and kept in the scratch folder, and its size
function painting(name) {
  const raw = LOOK + '/' + (SHOUT ? 'shout-' : '') + name + '.art', png = SHOUT ? '../shout/art/' + name + '.png' : '../' + name + '.png';
  const head = readFileSync(png), W0 = SHOUT ? head.readUInt32BE(16) : 1280, H0 = SHOUT ? head.readUInt32BE(20) : 1162;
  if (!existsSync(raw) || statSync(raw).mtimeMs < statSync(png).mtimeMs)
    save(raw, execFileSync('magick', [png, '-depth', '8', 'rgba:-'], {maxBuffer: 64 << 20, windowsHide: true}));
  const src = readFileSync(raw);
  if (src.length !== W0 * H0 * 4) throw Error('Wrong painting size: ' + name);
  // A drawing's alpha is plain coverage; from here on 160 stands for none, as in the paintings
  if (SHOUT) for (let i = 3; i < src.length; i += 4) src[i] = src[i] < 3 ? 0 : 160 + Math.round(95 * src[i] / 255);
  return {full: src, W0, H0};
}

// The idle sprite's pixels as palette slots (bank 1 adds 16) and the six palettes
function fighter(id, idle) {
  const dat = inTree('ports/build-dist/disc/PL' + id + '_DAT.BIN');
  const out = scratch + '/' + id + '_codes', txt = out + '/spr_' + idle.toString(16).padStart(4, '0') + '.txt';
  if (!existsSync(txt))
    execFileSync(inTree('tools/c/build/sprite_export.exe'), ['--dat', dat, '--spr', String(idle), '--out', out, '--codes'], {windowsHide: true});
  const codes = readFileSync(txt, 'utf8');
  const [, width, height] = codes.match(/: (\d+)x(\d+)/);
  const pixels = Buffer.alloc(width * height);
  for (const [, bank, body] of codes.matchAll(/bank (\d+)\r?\n([\s\S]*?)(?=bank |$)/g)) {
    const grid = body.split(/\r?\n/).slice(3, 3 + Number(height)).map(line => line.slice(6)).join('');
    if (+bank > 1 || grid.length !== pixels.length) throw Error('Invalid sprite grid for ' + id);
    for (let i = 0; i < grid.length; i++) if (/[0-9a-f]/.test(grid[i])) pixels[i] = 16 * bank + parseInt(grid[i], 16);
  }
  const data = readFileSync(dat), start = data.readUInt32LE(8);
  const colors = Array.from({length: 6}, (_, n) => Array.from({length: 32}, (_, s) => {
    const c = data.readUInt16LE(start + 256 * n + 2 * s);
    return [8, 4, 0].map(k => ((c >> k) & 15) * 17);
  }));
  // Slots from 240 on are the fixed colours, the same whatever the fighter wears (format.md, "Fixed colours")
  for (const P of colors) {
    for (let s = 32; s < 256; s++) P[s] = [0, 0, 0];
    for (const [s, hex] of Object.entries(JSON.parse(readFileSync('fixed.json')))) P[s] = [...hex].map(d => 17 * parseInt(d, 16));
  }
  return {sprite: {width: +width, height: +height, pixels}, colors};
}

// A binary heap over typed arrays: pops the pixel with the lowest cost
class Heap {
  constructor(n) { this.k = new Float64Array(n); this.v = new Int32Array(n); this.n = 0; }
  push(k, v) {
    if (this.n === this.k.length) {
      const K = new Float64Array(2 * this.n), V = new Int32Array(2 * this.n);
      K.set(this.k); V.set(this.v); this.k = K; this.v = V;
    }
    const K = this.k, V = this.v;
    let i = this.n++;
    while (i > 0) {
      const p = (i - 1) >> 1;
      if (K[p] <= k) break;
      K[i] = K[p]; V[i] = V[p]; i = p;
    }
    K[i] = k; V[i] = v;
  }
  pop() {
    const K = this.k, V = this.v, top = V[0];
    this.key = K[0];
    const n = --this.n, k = K[n], v = V[n];
    let i = 0;
    for (;;) {
      let c = 2 * i + 1;
      if (c >= n) break;
      if (c + 1 < n && K[c + 1] < K[c]) c++;
      if (K[c] >= k) break;
      K[i] = K[c]; V[i] = V[c]; i = c;
    }
    K[i] = k; V[i] = v;
    return top;
  }
}

const points = path => path.trim().split(/\s+/).map(p => p.split(',').map(Number));

// A stroke's pixels, drawn with a radius of 3 (or its own)
function strokePixels(path, left, top, w, h, opaque, radius = 3) {
  const pts = points(path).map(([x, y]) => [x - left, y - top]);
  const out = new Set();
  const dot = (x, y) => {
    for (let dy = -radius; dy <= radius; dy++) for (let dx = -radius; dx <= radius; dx++) {
      if (dx * dx + dy * dy > radius * radius) continue;
      const X = Math.round(x + dx), Y = Math.round(y + dy);
      if (X >= 0 && Y >= 0 && X < w && Y < h && opaque[Y * w + X]) out.add(Y * w + X);
    }
  };
  if (pts.length === 1) dot(...pts[0]);
  for (let k = 1; k < pts.length; k++) {
    const [x0, y0] = pts[k - 1], [x1, y1] = pts[k];
    const n = Math.max(1, Math.ceil(Math.hypot(x1 - x0, y1 - y0)));
    for (let t = 0; t <= n; t++) dot(x0 + (x1 - x0) * t / n, y0 + (y1 - y0) * t / n);
  }
  return [...out];
}

// The pixels whose middle lies in a polygon
export function inside(polygon, left, top, w, h) {
  const pts = polygon.map(([x, y]) => [x - left, y - top]), ys = pts.map(p => p[1]), out = [];
  for (let y = Math.max(0, Math.floor(Math.min(...ys))); y < Math.min(h, Math.ceil(Math.max(...ys))); y++) {
    const cross = [];
    for (let i = 0, j = pts.length - 1; i < pts.length; j = i++) {
      const [u, v] = pts[i], [a, b] = pts[j];
      if ((v > y + .5) !== (b > y + .5)) cross.push(u + (a - u) * (y + .5 - v) / (b - v));
    }
    cross.sort((a, b) => a - b);
    for (let c = 0; c + 1 < cross.length; c += 2)
      for (let x = Math.max(0, Math.ceil(cross[c] - .5)); x < Math.min(w, Math.ceil(cross[c + 1] - .5)); x++) out.push(y * w + x);
  }
  return out;
}

// Spread labels over free pixels along the path of least cost. A step costs 1, plus the colour
// change, plus how far the pixel's hue lies from the source's; `drawn` pixels of another label
// cost a little more, so where the paint has no edge the traced line stands.
function spread(art, w, h, label, free, sources, tune, drawn) {
  const {L, A, B, opaque, scale = 1} = art;
  const size = w * h, STEP = tune.edge ?? 80, HUE = (tune.hue ?? 210) / scale, TOL = tune.tolerance ?? 0.025, PRIOR = 3 / scale, ONE = 1 / scale;
  const dist = new Float64Array(size).fill(Infinity), from = new Int32Array(size).fill(-1);
  const heap = new Heap(1 << 18), hueA = [], hueB = [];
  sources.forEach((s, k) => {
    hueA.push(s.a); hueB.push(s.b);
    for (const i of s.pixels) if (dist[i] > 0) { dist[i] = 0; from[i] = k; label[i] = s.label; heap.push(0, i); }
  });
  while (heap.n) {
    const i = heap.pop(), d = heap.key;
    if (d > dist[i]) continue;
    const s = from[i], x = i % w, lab = label[i];
    for (let q = 0; q < 4; q++) {
      const j = q === 0 ? (x > 0 ? i - 1 : -1) : q === 1 ? (x < w - 1 ? i + 1 : -1) : q === 2 ? i - w : i + w;
      if (j < 0 || j >= size || !opaque[j] || !free[j]) continue;
      const dE = Math.hypot(L[j] - L[i], A[j] - A[i], B[j] - B[i]);
      const off = Math.hypot(A[j] - hueA[s], B[j] - hueB[s]) * Math.min(1, Math.hypot(A[j], B[j]) / 0.04);
      const nd = d + ONE + STEP * dE + HUE * Math.max(0, off - TOL) + (drawn && drawn[j] !== lab ? PRIOR : 0);
      if (nd < dist[j]) { dist[j] = nd; from[j] = s; label[j] = lab; heap.push(nd, j); }
    }
  }
}

// Mean hue of some pixels, leaving ink out where there is any paint
function hueOf(art, pixels) {
  let n = 0, a = 0, b = 0;
  for (const i of pixels) if (art.L[i] > 0.35) { a += art.A[i]; b += art.B[i]; n++; }
  if (!n) for (const i of pixels) { a += art.A[i]; b += art.B[i]; n++; }
  return {a: a / n, b: b / n};
}

// Labels: strokes grow over the paint, then traced regions are laid over them in order, and the
// strip along each traced edge is grown again from both sides so the edge settles on the ink. The
// pixels of a region drawn exactly (snap 0) are marked 1 in `fixed`, those of the pins 2.
export function labelsOf(art, map, partNames, left, top, w, h, fixed) {
  const size = w * h, {opaque, scale = 1} = art;
  const label = new Uint8Array(size);
  const num = part => {
    const k = partNames.indexOf(part);
    if (k < 0) throw Error(map.name + ': unknown part ' + part);
    return k + 1;
  };
  const sources = [];
  for (const [part, path, opt] of map.seeds) {
    const px = strokePixels(path, left, top, w, h, opaque, opt?.radius ?? 3 * scale);
    if (!px.length) { console.warn('  stroke off the art: ' + part + ' ' + path); continue; }
    sources.push({label: num(part), pixels: px, ...hueOf(art, px)});
  }
  spread(art, w, h, label, new Uint8Array(size).fill(1), sources, map.tune ?? {});
  const pinned = out => {
    for (const [part, path] of map.pins ?? []) {
      const lab = num(part), px = points(path).length < 3
        ? strokePixels(path, left, top, w, h, opaque, 0) : inside(points(path), left, top, w, h).filter(i => opaque[i]);
      for (const i of px) { out[i] = lab; fixed[i] = 2; }
    }
    return out;
  };
  if (!map.regions?.length) return pinned(label);

  const owner = new Int16Array(size).fill(-1), grown = label.slice();
  map.regions.forEach(([part, path], k) => {
    const lab = part === null ? 0 : num(part);
    for (const i of inside(points(path), left, top, w, h)) if (opaque[i]) { label[i] = lab || grown[i]; owner[i] = lab ? k : -1; }
  });
  // Distance to the nearest traced edge, up to each region's snap width
  const snapOf = k => k < 0 ? Infinity : map.regions[k][2]?.snap ?? map.snap ?? 5 * scale;
  const reach = new Float32Array(size), dist = new Int16Array(size).fill(999), queue = [];
  for (let i = 0; i < size; i++) if (opaque[i]) {
    const x = i % w;
    for (const j of [x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, i - w, i + w]) {
      if (j < 0 || j >= size || !opaque[j] || label[j] === label[i] || (owner[i] < 0 && owner[j] < 0)) continue;
      const r = owner[i] > owner[j] ? snapOf(owner[i]) : snapOf(owner[j]);
      if (dist[i]) { dist[i] = 0; reach[i] = r; queue.push(i); } else reach[i] = Math.min(reach[i], r);
    }
  }
  for (let q = 0; q < queue.length; q++) {
    const i = queue[q], x = i % w;
    if (dist[i] + 1 >= reach[i]) continue;
    for (const j of [x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, i - w, i + w])
      if (j >= 0 && j < size && opaque[j] && label[j] === label[i] && dist[j] > dist[i] + 1) { dist[j] = dist[i] + 1; reach[j] = reach[i]; queue.push(j); }
  }
  const free = new Uint8Array(size), drawn = label.slice(), rim = [];
  for (const i of queue) {
    if (reach[i] <= 0) continue;
    // The middle line of a thin shape stays put
    let ridge = true;
    for (const d of [-w - 1, -w, -w + 1, -1, 1, w - 1, w, w + 1])
      if (label[i + d] === label[i] && opaque[i + d] && dist[i + d] > dist[i]) { ridge = false; break; }
    if (!ridge) free[i] = 1;
  }
  for (const i of queue) if (free[i]) for (const j of [i - 1, i + 1, i - w, i + w]) if (j >= 0 && j < size && opaque[j] && !free[j]) rim.push(j);
  const near = [...new Set(rim)].map(i => {
    const x0 = i % w, y0 = (i - x0) / w, px = [], far = 5 * scale;
    for (let y = Math.max(0, y0 - far); y <= Math.min(h - 1, y0 + far); y++) for (let x = Math.max(0, x0 - far); x <= Math.min(w - 1, x0 + far); x++) {
      const j = y * w + x;
      if (opaque[j] && !free[j] && drawn[j] === drawn[i]) px.push(j);
    }
    return {label: drawn[i], pixels: [i], ...hueOf(art, px)};
  });
  const out = drawn.slice();
  spread(art, w, h, out, free, near, map.tune ?? {}, drawn);
  for (const i of owner.keys()) if (owner[i] >= 0 && snapOf(owner[i]) === 0) fixed[i] = 1;
  return pinned(out);
}

const PAINT = 0.36;  // a pixel darker than this is ink
const around = (i, w, size) => [i % w > 0 ? i - 1 : -1, i % w < w - 1 ? i + 1 : -1, i - w, i + w].filter(j => j >= 0 && j < size);

// How usual each paint pixel's colour is in each part: every part's colours are counted in OKLab
// cells. `at` is -1 for ink.
function looks({L, A, B, opaque}, label, parts, size) {
  const NB = 34, cells = 12 * NB * NB, hist = parts.map(() => new Float32Array(cells)), total = parts.map(() => 0);
  const at = new Int32Array(size).fill(-1), bin = v => Math.min(NB - 1, Math.max(0, Math.floor((v + .34) / .02)));
  for (let i = 0; i < size; i++) if (opaque[i] && L[i] > PAINT) {
    const c = at[i] = (Math.min(11, Math.floor(L[i] * 12)) * NB + bin(A[i])) * NB + bin(B[i]), k = label[i] - 1;
    total[k]++;
    for (let dl = -1; dl <= 1; dl++) for (let da = -1; da <= 1; da++) for (let db = -1; db <= 1; db++) {
      const n = c + (dl * NB + da) * NB + db;
      if (n >= 0 && n < cells) hist[k][n] += 1 / ((1 + Math.abs(dl)) * (1 + Math.abs(da)) * (1 + Math.abs(db)));
    }
  }
  return {at, own: (k, i) => (hist[k][at[i]] + 1) / (total[k] + 200), other: (k, i) => hist[k][at[i]] / (total[k] + 200)};
}

// Give the pixels a leak left on a border, and the scraps a border cut off, to the part they look
// like. A leak runs on from the neighbour's own paint, with no ink between; a colour beyond an ink
// line is reflected light, and stays. Pixels drawn exactly are left alone.
export function settle(art, label, parts, w, h, fixed, limit) {
  const size = w * h, look = looks(art, label, parts, size), before = label.slice(), {L, A, B, scale = 1} = art;
  const runs = (i, j) => look.at[j] >= 0 && Math.hypot(L[j] - L[i], A[j] - A[i], B[j] - B[i]) < 0.07;
  for (let round = 0; round < 3 * scale; round++) {
    const was = label.slice();
    for (let i = 0; i < size; i++) if (look.at[i] >= 0 && !fixed[i]) {
      const own = was[i] - 1;
      let best = 8 * look.own(own, i);
      for (const j of around(i, w, size)) if (was[j] && was[j] !== was[i] && !fixed[j] && runs(i, j)) {
        const q = look.other(was[j] - 1, i);
        if (q > best) { best = q; label[i] = was[j]; }
      }
    }
  }
  for (const {pixels} of patches(label, i => label[i], w, h)) {
    if (pixels.length > limit || pixels.some(i => fixed[i])) continue;
    const edge = {}, paint = pixels.filter(i => look.at[i] >= 0);
    for (const i of pixels) for (const j of around(i, w, size))
      if (label[j] && label[j] !== label[i] && (!paint.length || (look.at[i] >= 0 && runs(i, j)))) edge[label[j]] = (edge[label[j]] || 0) + 1;
    const to = Object.keys(edge).sort((a, b) => edge[b] - edge[a])[0];
    if (!to) continue;
    const sum = f => paint.reduce((t, i) => t + Math.log(f(i)), 0);
    if (!paint.length || sum(i => look.other(to - 1, i) + 1e-6) >= sum(i => look.own(label[pixels[0]] - 1, i))) for (const i of pixels) label[i] = +to;
  }
  return before.reduce((n, v, i) => n + (v !== label[i]), 0);
}

// A border belongs on its ink line. A pixel on the far slope of the line, with the ink between it and
// its own part, goes to the part on its side.
export function cross({L, A, B, opaque, scale = 1}, label, w, h, fixed) {
  const size = w * h, INK = 0.3;
  let moved = 0;
  for (let round = 0; round < 2 * scale; round++) {
    const was = label.slice();
    for (let i = 0; i < size; i++) if (opaque[i] && !fixed[i]) {
      const x = i % w, y = (i - x) / w, own = was[i];
      let best = 0.04;
      for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
        const cell = n => x + n * dx < 0 || x + n * dx >= w || y + n * dy < 0 || y + n * dy >= h || !opaque[i + n * (dy * w + dx)] ? -1 : i + n * (dy * w + dx);
        const j = cell(-scale), j2 = cell(-2 * scale), n1 = cell(scale), n2 = cell(2 * scale);
        if (j < 0 || j2 < 0 || n1 < 0 || was[j] === own || was[j2] !== was[j] || fixed[j] || was[n1] !== own) continue;
        if (scale > 1 && was[cell(-1)] !== was[j]) continue;
        // darker towards the own part, down to the ink; lighter towards the other
        const low = n2 >= 0 && was[n2] === own && L[n2] < L[n1] ? n2 : n1;
        if (L[low] > INK || L[n1] > L[i] - 0.03 || L[j] < L[i] - 0.01 || Math.max(L[j], L[j2]) < PAINT) continue;
        // and its colour runs on into the other
        const up = L[j2] > L[j] ? j2 : j, t = L[i] / Math.max(L[up], 0.01);
        if (Math.hypot(A[i] - t * A[up], B[i] - t * B[up]) > 0.05) continue;
        // and it does not stick out alone
        if ([-w - 1, -w, -w + 1, -1, 1, w - 1, w, w + 1].filter(d => was[i + d] === was[j]).length < 3) continue;
        const drop = L[i] - L[low];
        if (drop > best) { best = drop; label[i] = was[j]; }
      }
      if (label[i] !== own) moved++;
    }
  }
  return moved;
}

// Distance of each painted pixel to the outside, diagonals counting 1, up to `most`
function depthOf(opaque, w, h, most) {
  const depth = new Uint8Array(w * h).fill(most);
  let ring = [];
  for (let i = 0; i < w * h; i++) if (!opaque[i]) { depth[i] = 0; ring.push(i); }
  for (let d = 1; d < most; d++) {
    const next = [];
    for (const i of ring) {
      const x = i % w, y = (i - x) / w;
      for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
        const j = i + dy * w + dx;
        if (x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < h && depth[j] > d) { depth[j] = d; next.push(j); }
      }
    }
    ring = next;
  }
  return depth;
}

// The light fringe the scan left outside the ink outline, as [pixel, the ink pixel whose tone it
// takes]. Two kinds: a pixel at most 2 from the outside with the outline on its inner side and none
// on its outer side, and a thin strip in the fringe's own orange, up to 3 deep, with the outside along
// one side of it and ink along the other. The pixels in `keep` (small details, such as an eye on the silhouette, and pins) are left alone.
function fringe({L, A, B, opaque, scale: f = 1}, w, h, keep) {
  const size = w * h, depth = depthOf(opaque, w, h, 3 * f + 1), out = new Map(), r3 = 3 * f, r2 = 2 * f;
  for (let i = 0; i < size; i++) if (opaque[i] && !keep[i] && depth[i] <= r2) {
    const x = i % w, y = (i - x) / w;
    let gx = 0, gy = 0, ink = -1, outer = false;
    const cell = (dx, dy) => x + dx < 0 || x + dx >= w || y + dy < 0 || y + dy >= h ? -1 : i + dy * w + dx;
    for (let dy = -r3; dy <= r3; dy++) for (let dx = -r3; dx <= r3; dx++) { const j = cell(dx, dy); if (j >= 0 && opaque[j]) { gx += dx; gy += dy; } }
    const g = Math.hypot(gx, gy);
    if (!g) continue;
    for (let dy = -r2; dy <= r2; dy++) for (let dx = -r2; dx <= r2; dx++) {
      const j = cell(dx, dy), far = Math.hypot(dx, dy) / f;
      if (j < 0 || !opaque[j] || !far || far > 2.3 || L[j] > 0.45 || L[j] > L[i] - 0.04) continue;
      if (depth[j] < depth[i] && far < 1.5) outer = true;
      if ((dx * gx + dy * gy) / (far * f * g) > 0.7 && (ink < 0 || L[j] < L[ink])) ink = j;
    }
    if (ink >= 0 && !outer) out.set(i, ink);
  }
  const warm = new Uint8Array(size);
  for (let i = 0; i < size; i++) if (opaque[i] && L[i] > PAINT) {
    const hue = Math.atan2(B[i], A[i]) * 180 / Math.PI;
    if (hue > 45 && hue < 95 && Math.hypot(A[i], B[i]) > 0.025) warm[i] = 1;
  }
  for (const {pixels} of patches(warm, () => 1, w, h)) {
    if (pixels.some(i => keep[i] || depth[i] > r3)) continue;
    const wall = [];
    let open = 0;
    for (const i of pixels) for (const j of around(i, w, size)) if (!opaque[j]) open++; else if (!warm[j] && L[j] < PAINT) wall.push(j);
    if (open < 0.6 * pixels.length || wall.length < 0.6 * pixels.length) continue;
    const ink = wall.reduce((a, j) => L[j] < L[a] ? j : a);
    for (const i of pixels) out.set(i, ink);
  }
  // A gap in the outline: darker than the paint inside it, with the inked outline on both sides of it
  // along the edge and no ink beside it
  const gaps = [];
  for (let i = 0; i < size; i++) if (opaque[i] && !keep[i] && !out.has(i) && depth[i] <= r2 && L[i] > 0.3 && L[i] < 0.6) {
    const x = i % w, y = (i - x) / w;
    let gx = 0, gy = 0;
    const cell = (dx, dy) => x + dx < 0 || x + dx >= w || y + dy < 0 || y + dy >= h ? -1 : i + dy * w + dx;
    for (let dy = -r3; dy <= r3; dy++) for (let dx = -r3; dx <= r3; dx++) { const j = cell(dx, dy); if (j >= 0 && opaque[j]) { gx += dx; gy += dy; } }
    const g = Math.hypot(gx, gy);
    if (!g) continue;
    const side = [-1, -1], inner = [];
    let beside = false;
    for (let dy = -r3; dy <= r3; dy++) for (let dx = -r3; dx <= r3; dx++) {
      const j = cell(dx, dy), far = Math.hypot(dx, dy) / f;
      if (j < 0 || !opaque[j] || !far || far > 3.2) continue;
      const along = (dy * gx - dx * gy) / (far * f * g), into = (dx * gx + dy * gy) / (far * f * g);
      if (Math.abs(into) > 0.7 && far < 2.3 && (L[j] < 0.3 || out.has(j))) beside = true;
      if (into > 0.8 && far >= 2) inner.push(L[j]);
      else if (Math.abs(along) > 0.9 && far < 2.3 && depth[j] <= r2 && (L[j] < 0.3 || out.has(j))) {
        const k = along > 0 ? 1 : 0, tone = out.get(j) ?? j;
        if (side[k] < 0 || L[tone] < L[side[k]]) side[k] = tone;
      }
    }
    if (!beside && side[0] >= 0 && side[1] >= 0 && inner.length && L[i] < inner.reduce((a, b) => a + b, 0) / inner.length - 0.08) gaps.push([i, L[side[0]] < L[side[1]] ? side[0] : side[1]]);
  }
  for (const [i, ink] of gaps) out.set(i, ink);
  return [...out];
}

// Where the painting fades out over many pixels its colours are clean, not mixed with the glow
// around the figure
function fading(src, w, h) {
  const out = new Uint8Array(w * h), half = i => src[4 * i + 3] > 160 && src[4 * i + 3] < 250;
  for (let y = 2; y < h - 2; y++) for (let x = 2; x < w - 2; x++) {
    let all = true;
    for (let dy = -2; dy <= 2 && all; dy++) for (let dx = -2; dx <= 2; dx++) if (!half((y + dy) * w + x + dx)) { all = false; break; }
    if (all) for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) out[(y + dy) * w + x + dx] = 1;
  }
  return out;
}

// Keep a measured curve's stops at least 16 tones apart, so the paper's grain never swings
// a flat area from one slot to the next
function apart(curve) {
  const c = [...curve];
  for (let round = 0; round < 40; round++) for (let t = 2; t + 2 < c.length; t += 2) {
    const short = 16 - (c[t + 2] - c[t]);
    if (short > 0) { c[t] -= short / 2; c[t + 2] += short / 2; }
  }
  for (let t = 0; t < c.length; t += 2) c[t] = Math.round(t ? Math.max(c[t], c[t - 2] + 1) : c[t]);
  return c;
}

// Even out the paper's grain in a part's tones: each pixel becomes the mean of the part's pixels
// around it whose tone is near its own, so ink and hatching stay sharp
let plane = new Float64Array(0);
function smooth(raw, idx, w, h, range, r) {
  if (plane.length !== w * h) plane = new Float64Array(w * h);
  plane.fill(NaN);
  idx.forEach((i, n) => { plane[i] = raw[n]; });
  return idx.map((i, n) => {
    const x = i % w, y = (i - x) / w, v = raw[n];
    let sum = 0, all = 0;
    for (let dy = -r; dy <= r; dy++) for (let dx = -r; dx <= r; dx++) {
      if (x + dx < 0 || x + dx >= w || y + dy < 0 || y + dy >= h) continue;
      const u = plane[i + dy * w + dx], t = (u - v) / range;
      if (!(t * t < 4)) continue;
      const k = 1 / (1 + t * t * t * t * 4);
      sum += k * u; all += k;
    }
    return all ? sum / all : v;
  });
}

function build(name) {
  const map = JSON.parse(readFileSync(FOLDER + '/' + name + '.json')), {full, W0, H0} = painting(name);
  const [left, top, w, h] = map.crop ?? [0, 0, W0, H0], size = w * h, src = Buffer.alloc(size * 4);
  // The distances in pixels were tuned on the paintings; the drawings are twice as large
  const scale = SHOUT ? map.scale ?? 2 : 1, area = scale * scale;
  for (let y = 0; y < h; y++) full.copy(src, y * w * 4, ((top + y) * W0 + left) * 4, ((top + y) * W0 + left + w) * 4);
  let outside = 0;
  for (let i = 0; i < W0 * H0; i++) if (full[4 * i + 3] > 160) {
    const x = i % W0, y = (i - x) / W0;
    if (x < left || y < top || x >= left + w || y >= top + h) outside++;
  }
  if (outside) console.warn('  ' + outside + ' painted pixels lie outside the crop');
  const {sprite, colors} = fighter(map.id, map.idle);
  const counts = new Array(32).fill(0);
  for (const p of sprite.pixels) if (p) counts[p]++;
  const opaque = new Uint8Array(size);
  for (let i = 0; i < size; i++) opaque[i] = src[4 * i + 3] > 160 ? 1 : 0;
  const [L, A, B] = oklab(src, size), art = {L, A, B, opaque, scale};
  const parts = Object.keys(map.parts);
  const fixed = new Uint8Array(size), label = labelsOf(art, map, parts, left, top, w, h, fixed);
  let bare = 0;
  for (let i = 0; i < size; i++) if (opaque[i] && !label[i]) { bare++; label[i] = 1; }
  if (bare) console.warn('  ' + bare + ' painted pixels no stroke reaches (given to ' + parts[0] + ')');
  const clean = SHOUT ? new Uint8Array(size).fill(1) : fading(src, w, h);
  if (map.tidy !== 0) console.log('  ' + cross(art, label, w, h, fixed) + ' pixels moved to their side of the ink line');
  if (map.tidy !== 0) console.log('  ' + settle(art, label, parts, w, h, fixed, map.tidy ?? 12 * area) + ' border pixels moved to the part they look like');
  const total = parts.map(() => 0);
  for (const k of label) if (k) total[k - 1]++;
  const rim = map.fringe === false ? [] : fringe(art, w, h, label.map((k, i) => fixed[i] === 2 || (k && (total[k - 1] < 1000 * area || map.parts[parts[k - 1]].fringe === false)) ? 1 : 0));

  const lut = Buffer.alloc(size * 4), materials = {}, use = {};
  parts.forEach((key, k) => {
    const part = map.parts[key], idx = [];
    for (let i = 0; i < size; i++) if (label[i] === k + 1) idx.push(i);
    const weights = part.weights ?? weightsOf(src, idx.filter(i => {
      const y = 0.3 * src[4 * i] + 0.59 * src[4 * i + 1] + 0.11 * src[4 * i + 2];
      return y > 45 && y < 250 && src[4 * i + 3] > 250;
    }));
    const flat = i => src[4 * i] * weights[0] + src[4 * i + 1] * weights[1] + src[4 * i + 2] * weights[2];
    const raw = idx.map(i => clean[i] ? flat(i) : tone(src, 4 * i, weights));
    const values = map.smooth === 0 ? raw : smooth(raw, idx, w, h, map.smooth ?? 9, 3 * scale);
    const share = [...counts];
    part.share?.forEach((v, n) => { share[part.ramp[n]] = v; });
    const ink = part.ink === undefined ? map.ink : part.ink;
    const curve = part.curve ?? apart(curveOf(values.length ? values : [0, 255], {...part, ink}, share));
    materials[key] = [weights, curve];
    const seen = {};
    idx.forEach((i, n) => {
      const value = values[n], p = 4 * i;
      let t = 2;
      while (t + 2 < curve.length && value > curve[t]) t += 2;
      if (curve.length === 2) lut[p] = lut[p + 1] = curve[1];
      else {
        lut[p] = curve[t - 1]; lut[p + 1] = curve[t + 1];
        lut[p + 2] = Math.round(255 * Math.min(1, Math.max(0, (value - curve[t - 2]) / (curve[t] - curve[t - 2]))));
      }
      lut[p + 3] = Math.round(255 * (src[p + 3] - 160) / 95);
      const main = lut[p + 2] > 127 ? lut[p + 1] : lut[p];
      seen[main] = (seen[main] || 0) + 1;
    });
    use[key] = {pixels: idx.length, slots: Object.entries(seen).map(([s, n]) => s + ':' + Math.round(100 * n / idx.length) + '%').join(' ')};
  });

  // The approved bust is copied in byte for byte; its own parts label those pixels
  const kept = new Uint8Array(size);
  if (map.inner) {
    const bust = JSON.parse(readFileSync(map.inner + '.json')), [bl, bt, bw] = bust.crop;
    const approved = readFileSync(map.inner + '.lut');
    const shapes = bust.seeds ? null : regionShapes(bust.regions);
    const names = bust.seeds ? JSON.parse(readFileSync(scratch + '/' + map.inner + '.parts.json')).parts : null;
    const labels = bust.seeds ? readFileSync(scratch + '/' + map.inner + '.parts') : null;
    const alias = map.innerParts ?? {};
    // `redo` polygons are the spots of the approved bust that take this map's pixels instead
    const redo = (map.redo ?? []).map(path => ['redo', points(path)]);
    let seam = 0;
    for (let y = 0; y < bw; y++) for (let x = 0; x < bw; x++) {
      const X = bl + x - left, Y = bt + y - top;
      if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
      const i = Y * w + X, b = 4 * (y * bw + x);
      if (!opaque[i] || (redo.length && materialAt(redo, null, bl + x + .5, bt + y + .5))) continue;
      if ((x === 0 || y === 0 || x === bw - 1 || y === bw - 1) && [0, 1, 2].some(k => lut[4 * i + k] !== approved[b + k])) seam++;
      approved.copy(lut, 4 * i, b, b + 4);
      kept[i] = 1;
      const part = bust.seeds ? names[labels[b / 4] - 1] : materialAt(shapes, bust.base, bl + x + .5, bt + y + .5);
      const k = parts.indexOf(alias[part] ?? part);
      if (k >= 0) label[i] = k + 1;
    }
    console.log('  approved bust ' + map.inner + ' kept; ' + seam + ' of its edge pixels differ from the map outside it');
  }
  const edge = rim.filter(([i]) => !kept[i] || map.redoFringe), dark = edge.map(([, j]) => Buffer.from(lut.subarray(4 * j, 4 * j + 3)));
  edge.forEach(([i], n) => dark[n].copy(lut, 4 * i));
  save(FOLDER + '/' + name + '.lut', lut);

  const tag = LOOK + '/' + dir + '-' + name;
  save(tag + '.labels', label);
  const shades = colors.map(P => {
    const out = Buffer.alloc(size * 4);
    for (let i = 0; i < size * 4; i += 4) if (lut[i + 3]) {
      const a = P[lut[i]], b = P[lut[i + 1]], t = lut[i + 2];
      for (let k = 0; k < 3; k++) out[i + k] = Math.round(((255 - t) * a[k] + t * b[k]) / 255);
      out[i + 3] = lut[i + 3];
    }
    return out;
  });
  save(tag + '.six', Buffer.concat(shades));
  save(tag + '.src', src);
  save(tag + '.json', JSON.stringify({name, label: map.name, id: map.id, w, h, left, top, bust: map.bust, parts, colors, ramps: parts.map(p => map.parts[p].ramp), ink: map.ink,
    sprite: {width: sprite.width, height: sprite.height, pixels: [...sprite.pixels]}, counts}));
  for (const p of parts) console.log('  ' + p.padEnd(10) + String(use[p].pixels).padStart(7) + ' px  weights ' + materials[p][0].join(' ') + '  curve ' + JSON.stringify(materials[p][1]) + '  ' + use[p].slots);
  const asked = flags.find(f => f.startsWith('--check'));
  if (asked) {
    if (flags.includes('--bust')) kept.fill(0);
    for (const [i] of rim) kept[i] = 2;
    check(art, label, parts, w, h, left, top, kept, Number(asked.split('=')[1] ?? 14 * area), scale);
  }
}

// Patches whose paint looks like a neighbouring part's: every part's colours are counted, and a
// patch is listed when a part within 16 pixels uses its colours at least eight times as often.
function check(art, label, parts, w, h, left, top, kept, least, scale) {
  const size = w * h, n = parts.length, look = looks(art, label, parts, size), {at} = look;
  const G = 16 * scale, gw = Math.ceil(w / G), gh = Math.ceil(h / G), near = new Uint8Array(gw * gh * n);
  for (let i = 0; i < size; i++) if (at[i] >= 0) near[(Math.floor(Math.floor(i / w) / G) * gw + Math.floor(i % w / G)) * n + label[i] - 1] = 1;
  const want = new Uint8Array(size);
  for (let i = 0; i < size; i++) if (at[i] >= 0) {
    const gx = Math.floor(i % w / G), gy = Math.floor(Math.floor(i / w) / G), own = label[i] - 1;
    let best = 8 * look.own(own, i);
    for (let y = Math.max(0, gy - 1); y <= Math.min(gh - 1, gy + 1); y++) for (let x = Math.max(0, gx - 1); x <= Math.min(gw - 1, gx + 1); x++)
      for (let k = 0; k < n; k++) if (k !== own && near[(y * gw + x) * n + k]) {
        const q = look.other(k, i);
        if (q > best) { best = q; want[i] = k + 1; }
      }
  }
  // Patches in an approved bust or in the fringe are counted, not listed
  const mine = p => p.pixels.filter(i => kept[i]).length * 2 < p.pixels.length;
  const allSpots = patches(want, i => label[i] * 256 + want[i], w, h).filter(p => p.pixels.length >= least).sort((a, b) => b.pixels.length - a.pixels.length);
  const spots = allSpots.filter(mine);
  if (spots.length < allSpots.length) console.log('  ' + (allSpots.length - spots.length) + ' patches in the approved bust or the fringe are not listed');
  console.log('  -- paint that looks like a neighbouring part (' + spots.length + ' patches, largest first)');
  for (const p of spots.slice(0, 60)) console.log('  ' + (parts[label[p.pixels[0]] - 1] + ' -> ' + parts[want[p.pixels[0]] - 1] + '?').padEnd(24) + String(p.pixels.length).padStart(5) + ' px  ' + box(p, w, left, top));
  const bits = patches(label, i => label[i], w, h).map(p => ({...p, paint: p.pixels.filter(i => at[i] >= 0).length})).filter(p => p.pixels.length < 600 * scale * scale && p.paint >= 8 * scale * scale && mine(p)).sort((a, b) => b.paint - a.paint);
  console.log('  -- small separate pieces of a part (' + bits.length + ')');
  for (const p of bits.slice(0, 45)) console.log('  ' + parts[label[p.pixels[0]] - 1].padEnd(24) + String(p.pixels.length).padStart(5) + ' px  ' + box(p, w, left, top));
}
export function patches(on, key, w, h) {
  const seen = new Uint8Array(w * h), out = [];
  for (let s = 0; s < w * h; s++) if (on[s] && !seen[s]) {
    const k = key(s), pixels = [s];
    seen[s] = 1;
    for (let q = 0; q < pixels.length; q++) {
      const i = pixels[q], x = i % w;
      for (const j of [x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, i - w, i + w])
        if (j >= 0 && j < w * h && on[j] && !seen[j] && key(j) === k) { seen[j] = 1; pixels.push(j); }
    }
    out.push({pixels});
  }
  return out;
}
function box({pixels}, w, left, top) {
  let x0 = 1e9, y0 = 1e9, x1 = 0, y1 = 0;
  for (const i of pixels) { const x = i % w, y = (i - x) / w; x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
  const m = pixels[pixels.length >> 1];
  return 'x ' + (left + x0) + '-' + (left + x1) + '  y ' + (top + y0) + '-' + (top + y1) + '  at ' + (left + m % w) + ',' + (top + Math.floor(m / w));
}

if (main) for (const name of list.split(',')) { console.log(name + ' (' + dir + ')'); build(name); }
