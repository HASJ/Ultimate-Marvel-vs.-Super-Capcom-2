// Pictures of a group, enlarged, with their sections (format.md).
//   node view.mjs NAME GROUP OUT.png [now|loud|both|colour N|edit FILE] [ZOOM] [options]
// both (the usual one) puts the game's colours beside the sections in loud ones, colour N is the game's
// colour N (0 to 5) and edit FILE lays the colours of a test file (MVC2_SECTION_COLOURS) over colour 0.
//   --only 93,94       these pictures of the group, or any sprites
//   --crop 20-60,10-50 a part of each, x0-x1,y0-y1
//   --borders          a line where two sections touch, or a section and what has none
//   --grid             a faint line every 10 pixels
//   --wide 2400        the widest the PNG may get before the next picture starts a new row
//   --slots, --sections, --areas   print each picture as text: its slots as hex digits, its sections as
//                      letters, or its areas between ink lines. OUT.png may be - then.
// ZOOM is how many times as large, 8 if not given.
// A + between two such lines (NAME GROUP OUT.png ...) draws both in one run, and so on for any number.
import {readFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {png} from './dat.mjs';
import {areaOf, groupOf, labels, load, noMore, options, several, picturesOf, runText, spriteOf} from './sections.mjs';

const hex = h => [0, 2, 4].map(i => parseInt(h.slice(i, i + 2), 16));
const BACK = [92, 94, 112], EDGE = [40, 40, 50], RULE = [150, 152, 170], INK = [235, 235, 245];

// A sprite's colours, row by row, for a look: 'now', 'loud', 'colour N' or {edit: Map}
export function colours(F, k, look = 'loud', set = 0) {
  const s = spriteOf(F, k), {lab} = labels(F, k), rgb = new Uint8Array(3 * s.w * s.h);
  for (let t = 0; t < lab.length; t++) {
    const v = s.px[t], slot = v & 15, n = lab[t], q = F.sections[n - 1];
    let c = v ? F.D.color(set, v >> 4 & 7, slot) : BACK;
    if (look === 'loud' && n === -1) { const dark = .45 + .55 * Math.max(...c) / 255; c = [255 * dark, 0, 255 * dark]; } // not decided yet
    else if (look === 'loud' && q) {
      const at = [...Array(16).keys()].filter(i => q.mask >> i & 1), of = at.indexOf(slot);
      const shade = slot < 9 ? [1, .97, .9, .8, .7, .58, .5][slot - 2] : [1, .88, .76, .62, .5, .4][of];
      c = hex(q.loud).map(i => i * (shade ?? .5));
    } else if (look.edit && q) c = look.edit.get(q.name + ' ' + slot) ?? c;
    rgb.set(c, 3 * t);
  }
  return rgb;
}

// A test file's colours for this fighter's colour 0: '<id hex> <colour 0-5 or *> <section> <slot>=<ARGB4444> ...'
export function readEdit(F, path) {
  const out = new Map();
  for (const line of readFileSync(path, 'utf8').split(/\r?\n/)) {
    const [id, set, name, ...list] = line.replace(/#.*/, '').trim().split(/\s+/);
    if (!name || parseInt(id, 16) !== parseInt(F.conf.id, 16) || set !== '*' && set !== '0') continue;
    if (!F.number.has(name)) throw Error(path + ': no section ' + name);
    for (const p of list) {
      const [s, c] = p.split('='), slot = /^[a-f]$/i.test(s) ? parseInt(s, 16) : +s, v = parseInt(c, 16);
      if (!(slot >= 0 && slot < 16) || !(v >= 0)) throw Error(path + ': ' + p + ' is not <slot>=<ARGB4444>');
      out.set(name + ' ' + slot, [8, 4, 0].map(b => (v >> b & 15) * 17));
    }
  }
  return out;
}

const DIGITS = ['111101101101111', '010110010010111', '111001111100111', '111001111001111', '101101111001001', '111100111001111', '111100111101111', '111001001001001', '111101111101111', '111101111001111'];

function draw(F, list, out, looks, Z, o) {
  const TOP = 34, LEFT = 32, GAP = 16, panels = [];
  for (const k of list) {
    const s = spriteOf(F, k), [x0, x1, y0, y1] = o.crop ? [o.crop[0], Math.min(o.crop[1], s.w - 1), o.crop[2], Math.min(o.crop[3], s.h - 1)] : [0, s.w - 1, 0, s.h - 1];
    if (x1 < x0 || y1 < y0) throw Error('Picture ' + k + ' is ' + s.w + 'x' + s.h + ': nothing of it in the crop');
    panels.push(looks.map(look => ({k, s, look, x0, y0, w: x1 - x0 + 1, h: y1 - y0 + 1})));
  }
  // the pictures from left to right, a new row where the next one would pass the width
  let X = 0, Y = 0, tall = 0, W = 0;
  for (const p of panels) {
    const wide = p.length * (LEFT + p[0].w * Z + GAP);
    if (X && X + wide > o.wide) { X = 0; Y += tall; tall = 0; }
    p.forEach((q, i) => { q.X = X + LEFT + i * (LEFT + q.w * Z + GAP); q.Y = Y + TOP; });
    X += wide; W = Math.max(W, X); tall = Math.max(tall, TOP + p[0].h * Z + GAP);
  }
  const H = Y + tall, im = new Uint8Array(3 * W * H);
  for (let i = 0; i < im.length; i++) im[i] = EDGE[i % 3];
  const box = (x, y, w, h, c, a = 1) => {
    for (let v = Math.max(0, y); v < Math.min(H, y + h); v++) for (let u = Math.max(0, x); u < Math.min(W, x + w); u++) for (let i = 0; i < 3; i++) {
      const at = 3 * (v * W + u) + i;
      im[at] = im[at] * (1 - a) + c[i] * a;
    }
  };
  const write = (text, x, y, z, c) => [...text].forEach((d, i) => { for (let q = 0; q < 15; q++) if (DIGITS[d][q] === '1') box(x + 4 * z * i + z * (q % 3), y + z * (q / 3 | 0), z, z, c); });
  for (const q of panels.flat()) {
    const {s, X, Y, x0, y0, w, h} = q, rgb = colours(F, q.k, q.look === 'now' ? 'now' : q.look, q.look.set ?? 0), {lab, from} = labels(F, q.k);
    write(String(q.k), X, Y - 32, 3, INK);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
      const t = (y + y0) * s.w + x + x0;
      box(X + x * Z, Y + y * Z, Z, Z, rgb.subarray(3 * t, 3 * t + 3));
      if (q.look === 'loud' && from[t] >= 3 && Z > 4) box(X + x * Z + (Z >> 1) - 1, Y + y * Z + (Z >> 1) - 1, 2, 2, [0, 0, 0]);
    }
    if (o.grid) {
      for (let x = 0; x < w; x++) if ((x + x0) % 10 === 0) box(X + x * Z, Y, 1, h * Z, INK, .4);
      for (let y = 0; y < h; y++) if ((y + y0) % 10 === 0) box(X, Y + y * Z, w * Z, 1, INK, .4);
    }
    if (o.borders) {
      const shows = t => s.part[t] >= 0 && F.any >> (s.px[t] & 15) & 1, T = Math.max(1, Z >> 3), c = q.look === 'loud' ? [0, 0, 0] : [0, 255, 255];
      for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
        const t = (y + y0) * s.w + x + x0;
        if (x + 1 < w && shows(t) && shows(t + 1) && lab[t] !== lab[t + 1]) box(X + (x + 1) * Z - T, Y + y * Z, 2 * T, Z, c);
        if (y + 1 < h && shows(t) && shows(t + s.w) && lab[t] !== lab[t + s.w]) box(X + x * Z, Y + (y + 1) * Z - T, Z, 2 * T, c);
      }
    }
    // the ruler: a tick a pixel, a number where there is room, always at a pixel's middle (none under 4 times)
    if (Z < 4) continue;
    const step = Z >= 6 ? 5 : 10;
    for (let x = 0; x < w; x++) {
      const n = x + x0, m = X + x * Z + (Z >> 1);
      box(m, Y - (n % step ? 3 : 7), 1, n % step ? 3 : 7, RULE);
      if (n % step === 0) write(String(n), m - 4 * String(n).length + 1, Y - 18, 2, RULE);
    }
    for (let y = 0; y < h; y++) {
      const n = y + y0, m = Y + y * Z + (Z >> 1);
      box(X - (n % step ? 3 : 7), m, n % step ? 3 : 7, 1, RULE);
      if (n % step === 0) write(String(n), X - 7 - 8 * String(n).length, m - 5, 2, RULE);
    }
  }
  png(out, W, H, im);
  console.log(out + ': ' + W + 'x' + H + ', ' + list.length + ' pictures at ' + Z + ' times');
}

// A picture as text, with its coordinates along the top and the left
function grid(F, k, o, char) {
  const s = spriteOf(F, k), [a, b, c, d] = o.crop ?? [0, s.w - 1, 0, s.h - 1], xs = Array.from({length: Math.min(b, s.w - 1) - a + 1}, (_, i) => a + i);
  if (s.w > 99) console.log('    ' + xs.map(x => x / 100 | 0).join(''));
  console.log('    ' + xs.map(x => (x / 10 | 0) % 10).join('') + '\n    ' + xs.map(x => x % 10).join(''));
  for (let y = c; y <= Math.min(d, s.h - 1); y++) console.log(String(y).padStart(3) + ' ' + xs.map(x => char(y * s.w + x)).join(''));
}
const letter = n => String.fromCharCode(96 + n);

function areas(F, k) {
  const s = spriteOf(F, k), {lab} = labels(F, k), seen = new Uint8Array(lab.length), list = [];
  for (let t = 0; t < lab.length; t++) {
    if (seen[t] || s.part[t] < 0 || !(F.any >> (s.px[t] & 15) & 1)) continue;
    const area = areaOf(F, s, t);
    for (const q of area) seen[q] = 1;
    list.push(area.sort((a, b) => a - b));
  }
  const small = list.filter(a => a.length < 5).length;
  for (const a of list.filter(a => a.length > 4).sort((p, q) => q.length - p.length)) {
    const xs = a.map(t => t % s.w), of = {}, slots = [...new Set(a.map(t => s.px[t] & 15))].sort((p, q) => p - q);
    for (const t of a) { const n = lab[t] < 0 ? 'undecided' : F.names[lab[t]]; of[n] = (of[n] ?? 0) + 1; }
    const mid = a[a.length >> 1];
    console.log(String(a.length).padStart(5) + ' pixels, x ' + Math.min(...xs) + '-' + Math.max(...xs) + ', y ' + (a[0] / s.w | 0) + '-' + (a.at(-1) / s.w | 0) + ', fill from ' + runText([mid], s.w) + ', slots ' + slots.map(v => v.toString(16)).join('') + ': ' + Object.entries(of).sort((p, q) => q[1] - p[1]).map(([n, c]) => n + ' ' + c).join(', '));
  }
  if (small) console.log('and ' + small + ' areas of 1 to 4 pixels');
}

const loaded = new Map(); // a run draws many pictures from sources read once
function main(args) {
  const [o, rest] = options(args, ['--only', '--crop', '--wide'], ['--borders', '--grid', '--slots', '--sections', '--areas']);
  o.only = o.only?.split(',').map(Number);
  o.crop &&= o.crop.match(/^(\d+)-(\d+),(\d+)-(\d+)$/)?.slice(1).map(Number) ?? (() => { throw Error('--crop x0-x1,y0-y1'); })();
  o.wide = +(o.wide ?? 2400);
  const [name, group, out, mode = 'both', ...more] = rest;
  if (!out) throw Error('node view.mjs NAME GROUP OUT.png [now|loud|both|colour N|edit FILE] [ZOOM] [options] (see format.md)');
  const bare = /^\d+$/.test(mode), looks = {now: ['now'], loud: ['loud'], both: ['now', 'loud'], colour: [{set: +more[0]}], edit: [{edit: null}]}[bare ? 'both' : mode];
  if (!looks) throw Error('No look ' + mode);
  if (bare) more.unshift(mode);
  const named = mode === 'colour' || mode === 'edit', zoom = Number((named ? more[1] : more[0]) ?? 8);
  noMore(more, named ? 2 : 1);
  if (mode === 'colour' && !(looks[0].set >= 0 && looks[0].set < 6)) throw Error('colour 0 to 5');
  if (!(zoom >= 1 && zoom <= 32)) throw Error('ZOOM is 1 to 32');
  const from = name + ' ' + o.dir + ' ' + o.disc, F = loaded.get(from) ?? load(name, o, true), list = o.only ?? picturesOf(F, groupOf(F, group));
  loaded.set(from, F);
  for (const k of list) if (!F.picture.has(k)) throw Error('Sprite ' + k + ' does not show the body');
  for (const k of list) {
    const s = spriteOf(F, k), {lab} = labels(F, k), of = F.picture.get(k);
    if (o.slots || o.sections || o.areas) console.log('picture ' + k + ', ' + s.w + 'x' + s.h + (of === k ? '' : ', a copy of picture ' + of));
    if (o.slots) grid(F, k, o, t => s.part[t] >= 0 ? (s.px[t] & 15).toString(16) : s.px[t] ? ':' : '.');
    if (o.sections) grid(F, k, o, t => s.part[t] < 0 ? '.' : (s.px[t] & 15) === 1 ? '#' : lab[t] < 0 ? '?' : lab[t] ? letter(lab[t]) : '-');
    if (o.areas) areas(F, k);
  }
  if (o.sections) console.log('- no section, ? undecided, # ink' + F.sections.map((s, i) => ', ' + letter(i + 1) + ' ' + s.name).join(''));
  if (out === '-') return;
  if (mode === 'edit') looks[0].edit = readEdit(F, more[0]);
  draw(F, list, out, looks, zoom, o);
}

if (process.argv[1] && fileURLToPath(import.meta.url) === fileURLToPath(new URL('file:///' + process.argv[1].replaceAll('\\', '/')))) {
  const runs = several(process.argv.slice(2));
  for (const args of runs) try { main(args); } catch (e) { console.error(e.message); process.exitCode = 1; }
  if (runs.length < 2) console.log('(More than one to draw? Put them all in one run, with a + between: view.mjs storm 92 A.png both 12 --only 93 --crop 0-40,0-40 + storm 92 B.png ...)');
}
