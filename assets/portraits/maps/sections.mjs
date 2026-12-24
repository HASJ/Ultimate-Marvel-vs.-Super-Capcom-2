// The palette sections of a painting (format.md, "Sections"): v2/NAME.sections.json and the approved
// v2/NAME.lut make v2/NAME.sections.lut.
//   node sections.mjs SCRATCH NAME [--check] [--sheet OUT.png X,Y,W,H|all ZOOM LOOK[+LOOK...]]...
// --check lists what looks wrong. --sheet draws the painting, or an area of it in the original's
// coordinates, ZOOM times as large, one panel a LOOK beside the other:
//   art         the painting on a grid          lines      the painting with the sections' borders
//   loud        each section in its loud colour, with borders; a pixel left undecided is magenta
//   colour=N    the game's colour N (0 to 5)    edit=FILE  colours of a MVC2_SECTION_COLOURS file over colour 0
// Any number of --sheet draw in one run. The decoded painting is kept in SCRATCH/look, as full.mjs keeps it.
import {readFileSync, existsSync, mkdirSync, statSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {cross, inside, labelsOf, patches, save, settle} from './full.mjs';
import {oklab} from './seeded.mjs';
import {open, png} from '../../sections/dat.mjs';
import {compile, slotMask} from '../../sections/sections.mjs';
import {readEdit} from '../../sections/view.mjs';

const HERE = fileURLToPath(new URL('.', import.meta.url)).replaceAll('\\', '/');
const W0 = 1280, H0 = 1162;
const read = path => JSON.parse(readFileSync(path, 'utf8'));

// The fighter's sections, and the number of each section colour. The numbers are those of the sprites'
// pixels: the section file that sections.mjs of the sprites writes lists the colours, and they follow the
// slots of the palette lines that are parents.
function fighter(name) {
  const conf = read(HERE + '../../sections/' + name + '/sections.json');
  const F = {conf, line: conf.line ?? 0, sections: conf.sections.map(s => ({...s, mask: slotMask(s.slots)}))};
  F.number = new Map([['none', 0], ...F.sections.map((s, i) => [s.name, i + 1])]);
  const head = compile({...F, cells: new Map(), picture: new Map()}).bytes, n = head[5], m = head[6], list = [];
  for (let k = 0; k < m; k++) list.push([head[8 + 16 * n + 2 * k], head[9 + 16 * n + 2 * k]]);
  const first = 16 * new Set(list.map(([, parent]) => parent >> 4)).size;
  F.colour = new Map(list.map(([sec, parent], k) => [sec * 16 + (parent & 15), first + k])); // section * 16 + slot -> number
  F.parent = new Map(list.map(([, parent], k) => [first + k, parent & 15]));
  return F;
}

function painting(name, scratch) {
  const raw = scratch + '/look/' + name + '.art', file = HERE + '../' + name + '.png';
  mkdirSync(scratch + '/look', {recursive: true});
  if (!existsSync(raw) || statSync(raw).mtimeMs < statSync(file).mtimeMs)
    save(raw, execFileSync('magick', [file, '-depth', '8', 'rgba:-'], {maxBuffer: 16 << 20, windowsHide: true}));
  const src = readFileSync(raw);
  if (src.length !== W0 * H0 * 4) throw Error('Wrong painting size: ' + name);
  return src;
}

// A smooth line through the points of a region, for "curve": true. A point written twice is a corner.
function curved(path) {
  const all = path.trim().split(/\s+/).map(p => p.split(',').map(Number)), pts = [];
  for (const p of all) {
    const q = pts.at(-1);
    if (q && q[0] === p[0] && q[1] === p[1]) q[2] = true; else pts.push([p[0], p[1], false]);
  }
  const out = [], n = pts.length;
  for (let i = 0; i < n; i++) {
    const b = pts[i], c = pts[(i + 1) % n], a = b[2] ? b : pts[(i + n - 1) % n], d = c[2] ? c : pts[(i + 2) % n];
    const steps = Math.max(1, Math.ceil(Math.hypot(c[0] - b[0], c[1] - b[1]) / 2));
    // each end leaves along the line between its neighbours, as far as the shorter of the two sides
    const go = (p, q, r) => {
      const u = Math.hypot(q[0] - p[0], q[1] - p[1]), v = Math.hypot(r[0] - q[0], r[1] - q[1]), l = Math.hypot(r[0] - p[0], r[1] - p[1]) || 1;
      const s = Math.min(u || v, v || u, Math.hypot(c[0] - b[0], c[1] - b[1])) / l;
      return [(r[0] - p[0]) * s, (r[1] - p[1]) * s];
    };
    const g = go(a, b, c), k = go(b, c, d);
    for (let t = 0; t < steps; t++) {
      const s = t / steps, s2 = s * s, s3 = s2 * s;
      out.push([0, 1].map(e => Math.round(100 * ((2 * s3 - 3 * s2 + 1) * b[e] + (s3 - 2 * s2 + s) * g[e] + (3 * s2 - 2 * s3) * c[e] + (s3 - s2) * k[e])) / 100).join());
    }
  }
  return out.join(' ');
}

// A scrap of a section that a line cut off from the rest joins the section of its own kind it touches most.
// One that touches none (the tip of a lock, an earring) stays, and so do pinned pixels and pieces of more
// than `most` pixels.
function scraps(lab, sec, w, h, most, pinned) {
  for (let round = 0; round < 3; round++) {
    let moved = 0;
    const list = patches(lab, i => lab[i], w, h), largest = new Map();
    for (const {pixels: p} of list) largest.set(lab[p[0]], Math.max(largest.get(lab[p[0]]) ?? 0, p.length));
    for (const {pixels: p} of list) {
      const own = lab[p[0]], edge = new Map();
      if (p.length > most || p.length === largest.get(own) || p.some(i => pinned[i])) continue;
      for (const i of p) for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
        const x = i % w + dx, j = i + dy * w + dx;
        if (x >= 0 && x < w && j >= 0 && j < w * h && lab[j] && lab[j] !== own) edge.set(lab[j], (edge.get(lab[j]) ?? 0) + (dx && dy ? 1 : 3));
        else if (x >= 0 && x < w && j >= 0 && j < w * h && lab[j] === own && dx && dy && !p.includes(j)) edge.set(own, (edge.get(own) ?? 0) + 1);
      }
      const to = [...edge].sort((a, b) => b[1] - a[1])[0]?.[0];
      if (to && to !== own) { for (const i of p) { lab[i] = to; sec[i] = to - 1; } moved++; }
    }
    if (!moved) break;
  }
}

function label(name, scratch) {
  const F = fighter(name), map = read(HERE + 'v2/' + name + '.json'), source = read(HERE + 'v2/' + name + '.sections.json');
  const lut = readFileSync(HERE + 'v2/' + name + '.lut'), [left, top, w, h] = map.crop, size = w * h;
  if (lut.length !== 4 * size) throw Error('v2/' + name + '.lut is not the size of its crop');
  const full = painting(name, scratch), src = Buffer.alloc(size * 4);
  for (let y = 0; y < h; y++) full.copy(src, y * w * 4, ((top + y) * W0 + left) * 4, ((top + y) * W0 + left + w) * 4);
  const opaque = new Uint8Array(size);
  for (let i = 0; i < size; i++) opaque[i] = src[4 * i + 3] > 160 ? 1 : 0;
  const [L, A, B] = oklab(src, size), art = {L, A, B, opaque};

  // the parts of the approved map, as full.mjs lays them
  const parts = Object.keys(map.parts), held = new Uint8Array(size), part = labelsOf(art, map, parts, left, top, w, h, held);
  for (let i = 0; i < size; i++) if (opaque[i] && !part[i]) part[i] = 1;
  if (map.tidy !== 0) { cross(art, part, w, h, held); settle(art, part, parts, w, h, held, map.tidy ?? 12); }

  // Each kind of parts has a layer of its own, with the regions of its own sections: what is drawn for the
  // cloth never touches the gold line that runs across it, and the other way round
  const sec = new Int16Array(size), layers = [], names = ['none', ...F.sections.map(s => s.name)], used = new Set();
  const of = q => { if (!F.number.has(q)) throw Error('v2/' + name + '.sections.json: no section ' + q); return q; };
  for (const kind of source.kinds) {
    const on = new Uint8Array(parts.length + 1);
    for (const p of kind.parts) {
      const k = parts.indexOf(p) + 1;
      if (!k || used.has(p)) throw Error('v2/' + name + '.sections.json: the part ' + p + (k ? ' is in two kinds' : ' is not in v2/' + name + '.json'));
      used.add(p); on[k] = 1;
    }
    for (const q of [...kind.regions, ...kind.cuts ?? [], ...kind.pins ?? []]) of(q[0]);
    const regions = kind.regions.map(([q, path, opt]) => [q, opt?.curve ? curved(path) : path, opt]);
    const fixed = new Uint8Array(size), lab = labelsOf(art, {name: map.name, tune: map.tune, snap: kind.snap, seeds: [], regions, pins: []}, names, left, top, w, h, fixed);
    if (kind.tidy !== 0) cross(art, lab, w, h, fixed);
    layers.push(lab);
    const shape = path => { // a polygon, or a single pixel, or a line one pixel wide
      const pts = path.trim().split(/\s+/).map(p => p.split(',').map(Number));
      if (pts.length > 2) return inside(pts, left, top, w, h);
      const [[x0, y0], [x1, y1] = [x0, y0]] = pts, n = Math.max(1, Math.abs(x1 - x0), Math.abs(y1 - y0));
      return Array.from({length: n + 1}, (_, t) => (Math.round(y0 + (y1 - y0) * t / n) - top) * w + Math.round(x0 + (x1 - x0) * t / n) - left);
    };
    // a cut parts what the regions left of another section, exactly as drawn; then the pins
    for (const [q, from, path, opt] of kind.cuts ?? []) {
      const n = names.indexOf(of(from)) + 1;
      for (const i of shape(opt?.curve ? curved(path) : path)) if (lab[i] === n) lab[i] = names.indexOf(q) + 1;
    }
    const pinned = new Uint8Array(size);
    for (const [q, path] of kind.pins ?? []) for (const i of shape(path)) { lab[i] = names.indexOf(q) + 1; pinned[i] = 1; }
    const own = lab.map((n, i) => opaque[i] && on[part[i]] ? n : 0);
    for (let i = 0; i < size; i++) if (opaque[i] && on[part[i]]) sec[i] = lab[i] - 1; // -1: nothing drawn there
    scraps(own, sec, w, h, kind.tidy ?? 40, pinned);
  }
  // A few pixels at the silhouette have the tone of the outline beside them (full.mjs, the fringe), which
  // may be another kind's: gold on a cloth pixel. They take the section of that kind where it lies beside
  // them; a lone speck in the middle of a line keeps its section, and the game's own colour
  const shows = (i, n) => [0, 1].some(k => lut[4 * i + k] !== map.ink && F.sections[n - 1].mask >> lut[4 * i + k] & 1), was = sec.slice();
  const beside = (i, n) => [-1, 0, 1].some(dy => [-1, 0, 1].some(dx => was[i + dy * w + dx] === n && shows(i + dy * w + dx, n)));
  for (let i = 0; i < size; i++) if (sec[i] > 0 && lut[4 * i + 3] && !shows(i, sec[i])) {
    const lab = layers.find(q => q[i] > 1 && shows(i, q[i] - 1) && beside(i, q[i] - 1));
    if (lab) sec[i] = lab[i] - 1;
  }
  return {F, map, source, lut, left, top, w, h, size, src, art, parts, part, sec};
}

// The layer: each slot its pixel's section may show becomes that section colour's number
function layer({F, lut, sec, size}) {
  const out = Buffer.from(lut);
  for (let i = 0; i < size; i++) if (sec[i] > 0 && lut[4 * i + 3]) for (const k of [0, 1]) out[4 * i + k] = F.colour.get(sec[i] * 16 + lut[4 * i + k]) ?? lut[4 * i + k];
  return out;
}

const where = (M, i) => (M.left + i % M.w) + ',' + (M.top + Math.floor(i / M.w));

// With each section colour put back to its parent's slot, the layer must be the approved map
function prove(M, out) {
  for (let p = 0; p < out.length; p++) {
    const v = p % 4 < 2 ? M.F.parent.get(out[p]) ?? out[p] : out[p];
    if (v !== M.lut[p]) throw Error('The layer changes the painting at ' + where(M, p >> 2) + ', byte ' + p % 4 + ': ' + v + ' in place of ' + M.lut[p] + '. Nothing is written');
  }
}

function check(M) {
  const {F, sec, lut, w, h, size, map, parts, part, source} = M, names = i => i < 0 ? 'undecided' : i ? F.sections[i - 1].name : 'none';
  const say = (title, list, most = 60) => {
    console.log('-- ' + title + ': ' + list.length);
    for (const {pixels} of list.sort((a, b) => b.pixels.length - a.pixels.length).slice(0, most)) {
      const xs = pixels.map(i => i % w), ys = pixels.map(i => Math.floor(i / w)), min = v => v.reduce((a, b) => Math.min(a, b)), max = v => v.reduce((a, b) => Math.max(a, b));
      console.log('  ' + names(sec[pixels[0]]).padEnd(15) + parts[part[pixels[0]] - 1].padEnd(10) + String(pixels.length).padStart(6) + ' px  x ' + (M.left + min(xs)) + '-' + (M.left + max(xs)) + '  y ' + (M.top + min(ys)) + '-' + (M.top + max(ys)) + '  at ' + where(M, pixels[pixels.length >> 1]));
    }
  };
  const kinds = new Set(source.kinds.flatMap(k => k.parts)), drawn = i => M.art.opaque[i] && kinds.has(parts[part[i] - 1]);
  say('pixels of cloth, hair or gold that no region covers', patches(sec, i => sec[i], w, h).filter(p => sec[p.pixels[0]] < 0));
  say('pixels of cloth, hair or gold that a region says have no section', patches(sec.map((v, i) => v === 0 && drawn(i) ? 1 : 0), () => 1, w, h));
  const bits = patches(sec, i => sec[i], w, h).filter(p => sec[p.pixels[0]] > 0), most = new Map();
  for (const p of bits) most.set(sec[p.pixels[0]], Math.max(most.get(sec[p.pixels[0]]) ?? 0, p.pixels.length));
  say('scraps of a section cut off from the rest', bits.filter(p => p.pixels.length < 150 && p.pixels.length < most.get(sec[p.pixels[0]])), 90);
  // a pixel whose two slots are both strange to its section: the outline has slot 1 and is left out, and so
  // is a slot of no weight
  const slots = i => [lut[4 * i], lut[4 * i + 2] ? lut[4 * i + 1] : map.ink].filter(s => s !== map.ink), gold = s => s >= 10;
  const odd = sec.map((v, i) => lut[4 * i + 3] && v > 0 && slots(i).length && !slots(i).some(s => F.sections[v - 1].mask >> s & 1) ? 1 : 0);
  say('pixels in a section that has no colour for them', patches(odd, i => sec[i], w, h));
  const plain = sec.map((v, i) => lut[4 * i + 3] && v <= 0 && slots(i).some(s => gold(s) && s < 12) ? 1 : 0);
  say('gold in the map without a section', patches(plain, () => 1, w, h));
  const count = new Array(F.sections.length + 1).fill(0);
  for (const v of sec) if (v > 0) count[v]++;
  console.log('-- pixels of each section: ' + F.sections.map((s, i) => s.name + ' ' + count[i + 1]).join(', '));
}

const DIGITS = ['111101101101111', '010110010010111', '111001111100111', '111001111001111', '101101111001001', '111100111001111', '111100111101111', '111001001001001', '111101111101111', '111101111001111'];
const hex = c => [0, 2, 4].map(i => parseInt(c.slice(i, i + 2), 16));

function sheet(M, D, out, area, Z, looks) {
  const {F, sec, lut, w, h, left, top, src} = M, TOP = 20, LEFT = 34, GAP = 10, BACK = [92, 94, 112];
  const [X0, Y0, w1, h1] = area === 'all' ? M.map.crop : area.split(',').map(Number);
  const list = looks.split('+').map(q => {
    const [kind, arg] = q.split(/=(.*)/);
    if (!['art', 'lines', 'loud', 'colour', 'edit'].includes(kind)) throw Error('No look ' + q);
    return {kind, set: kind === 'colour' ? +arg : 0, edit: kind === 'edit' ? readEdit(F, arg) : null};
  });
  const W = LEFT + list.length * (w1 * Z + GAP), H = TOP + h1 * Z + GAP, rgb = new Uint8Array(3 * W * H).fill(30);
  const box = (x, y, bw, bh, c, k = 1) => {
    for (let v = Math.max(0, y); v < Math.min(H, y + bh); v++) for (let u = Math.max(0, x); u < Math.min(W, x + bw); u++)
      for (let e = 0, p = 3 * (v * W + u); e < 3; e++) rgb[p + e] = rgb[p + e] * (1 - k) + c[e] * k;
  };
  const write = (text, x, y) => [...text].forEach((d, n) => [...DIGITS[+d]].forEach((b, i) => { if (+b) box(x + 8 * n + 2 * (i % 3), y + 2 * Math.floor(i / 3), 2, 2, [225, 225, 235]); }));
  const at = (x, y) => x < left || y < top || x >= left + w || y >= top + h ? -1 : (y - top) * w + x - left;
  const loud = F.sections.map(s => hex(s.loud)), game = [0, 1, 2, 3, 4, 5].map(set => Array.from({length: 16}, (_, s) => D.color(set, F.line, s)));
  const step = [10, 20, 50, 100].find(s => s * Z >= 48) ?? 200;
  list.forEach((look, n) => {
    const X = LEFT + n * (w1 * Z + GAP), value = (slot, i) => look.edit && sec[i] > 0 ? look.edit.get(F.sections[sec[i] - 1].name + ' ' + slot) ?? game[0][slot] : game[look.set][slot];
    for (let y = 0; y < h1; y++) for (let x = 0; x < w1; x++) {
      const i = at(X0 + x, Y0 + y);
      let c = BACK;
      if (i >= 0 && lut[4 * i + 3]) {
        const p = 4 * i, a = lut[p + 3] / 255, t = lut[p + 2] / 255;
        if (look.kind === 'art' || look.kind === 'lines') c = [0, 1, 2].map(k => src[p + k]);
        else if (look.kind === 'loud') {
          const light = (.3 * src[p] + .59 * src[p + 1] + .11 * src[p + 2]) / 255;
          c = sec[i] > 0 ? loud[sec[i] - 1].map(v => v * (.25 + .75 * Math.min(1, 1.35 * light))) : sec[i] < 0 ? [255, 0, 255] : [0, 1, 2].map(k => src[p + k] * .8);
        } else { const lo = value(lut[p], i), hi = value(lut[p + 1], i); c = [0, 1, 2].map(k => (1 - t) * lo[k] + t * hi[k]); }
        c = c.map((v, k) => a * v + (1 - a) * BACK[k]);
      }
      box(X + x * Z, TOP + y * Z, Z, Z, c);
    }
    if (look.kind === 'loud' || look.kind === 'lines') {
      const T = Z >= 6 ? 2 : 1, c = look.kind === 'loud' ? [0, 0, 0] : [255, 0, 200];
      for (let y = 0; y < h1; y++) for (let x = 0; x < w1; x++) {
        const i = at(X0 + x, Y0 + y), r = at(X0 + x + 1, Y0 + y), d = at(X0 + x, Y0 + y + 1), on = j => j >= 0 && M.art.opaque[j];
        if (on(i) && on(r) && sec[i] !== sec[r]) box(X + (x + 1) * Z - (T >> 1), TOP + y * Z, T, Z, c);
        if (on(i) && on(d) && sec[i] !== sec[d]) box(X + x * Z, TOP + (y + 1) * Z - (T >> 1), Z, T, c);
      }
    }
    for (let x = Math.ceil(X0 / step) * step; x < X0 + w1; x += step) {
      if (look.kind === 'art') box(X + (x - X0) * Z, TOP, 1, h1 * Z, [0, 60, 255], .35);
      write(String(x), X + (x - X0) * Z - 8, 4);
    }
    for (let y = Math.ceil(Y0 / step) * step; y < Y0 + h1; y += step) {
      if (look.kind === 'art') box(X, TOP + (y - Y0) * Z, w1 * Z, 1, [0, 60, 255], .35);
      if (!n) write(String(y), 2, TOP + (y - Y0) * Z - 5);
    }
  });
  png(out, W, H, rgb);
}

function main(args) {
  const usage = 'node sections.mjs SCRATCH NAME [--check] [--sheet OUT.png X,Y,W,H|all ZOOM LOOK[+LOOK...]]...';
  const [scratch, name, ...rest] = args, sheets = [];
  let asked = false;
  if (!scratch || !name || name.startsWith('--')) throw Error(usage);
  while (rest.length) {
    const o = rest.shift();
    if (o === '--check') asked = true;
    else if (o === '--sheet' && rest.length > 3) sheets.push(rest.splice(0, 4));
    else throw Error('Not known here: ' + o + '. ' + usage);
  }
  const M = label(name, scratch), out = layer(M);
  prove(M, out);
  save(HERE + 'v2/' + name + '.sections.lut', out);
  let n = 0;
  for (let i = 0; i < M.size; i++) if (out[4 * i] > 15 || out[4 * i + 1] > 15) n++;
  console.log('v2/' + name + '.sections.lut: ' + n + ' pixels take a section colour; unedited it is v2/' + name + '.lut, byte for byte');
  if (asked) check(M);
  const D = sheets.length && open(M.F.conf.id);
  for (const [path, area, zoom, looks] of sheets) sheet(M, D, path, area, +zoom, looks);
}

try { main(process.argv.slice(2)); } catch (e) { console.error(e.message); process.exitCode = 1; }
