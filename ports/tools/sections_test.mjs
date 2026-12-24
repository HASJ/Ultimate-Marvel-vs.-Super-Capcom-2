// The files and the picture checks of sections_test.ps1: section files that label Storm's cells by a pattern, the
// colours that edit them, a disc whose palette has the same colours, and what the shots of two runs differ in.
//   node sections_test.mjs files DISC OUT SEC  DISC: the game data's folder; OUT: a folder on the same drive; SEC: the
//                                              installed section file, whose sections one of the files of colours names
//   node sections_test.mjs check RUNS          the checks over the runs' folders, one JSON line each
import {readFileSync, writeFileSync, mkdirSync, readdirSync, linkSync, copyFileSync, existsSync, rmSync} from 'node:fs';
import {join} from 'node:path';
import {open, lineOf, sprite} from '../../assets/sections/dat.mjs';

const ID = '2A', SLOTS = [...Array(15).keys()].map(i => i + 1);
const GROUPS = [[1, 5], [6, 10], [11, 15]], PATCHES = 4;    // the pattern: a section for each slot group in each of four patches
const patternAt = (no, nibble, slot) => slot && 1 + ((nibble >> 6) + no) % PATCHES * GROUPS.length + GROUPS.findIndex(([a, b]) => slot >= a && slot <= b);
const ONE = 5;                                              // the section coloured alone: patch1-6
const GREEN = 0xF0F0, each = s => 0xF00B | (s & 3) * 5 << 8 | (s >> 2) * 5 << 4;  // its colour, and one for each section
const IDLE = [66, 67, 68, 69, 70, 71, 72, 73], ALONE = 67;  // her stance's sprites, and the one with an exception
// a colour a slot, none of which the two fights show otherwise
export const LOUD = SLOTS.map(s => 0xF000 | (s & 1 ? 0xF : 0x1) << 8 | (s * 3 & 15) << 4 | (s & 2 ? 0xE : 0x3));

const u16 = v => [v & 255, v >> 8 & 255], u32 = v => [...u16(v & 65535), ...u16(v >>> 16)];
const fnv = raw => { let h = 0x811c9dc5; for (const v of raw) h = Math.imul(h ^ v, 0x01000193) >>> 0; return h; };
const runs = lab => { const o = []; for (let i = 0; i < lab.length;) { let n = 1; while (n < 255 && lab[i + n] === lab[i]) n++; o.push(lab[i], n); i += n; } return o; };

// sections: [{name, slots}]; cells: [{no, w, h, hash, lab}] by number; own: [{sprite, part, lab}] by sprite and part
function sec(sections, cells, own = []) {
  const colours = sections.flatMap((s, i) => s.slots.flatMap(q => [i + 1, q]));
  const head = [...Buffer.from('SEC1'), parseInt(ID, 16), sections.length, colours.length / 2, 0,
    ...sections.flatMap(s => [...Buffer.from(s.name.padEnd(16, '\0'))]), ...colours];
  let end = head.length + 4 + 12 * cells.length + 4 + 8 * own.length;
  const body = [], at = lab => { const r = runs(lab), p = end; body.push(Buffer.from(r)); end += r.length; return p; };
  const rows = cells.flatMap(c => [...u16(c.no), c.w / 8, c.h / 8, ...u32(c.hash), ...u32(at(c.lab))]);
  const extra = own.flatMap(e => [...u16(e.sprite), ...u16(e.part), ...u32(at(e.lab))]);
  return Buffer.concat([Buffer.from([...head, ...u32(cells.length), ...rows, ...u32(own.length), ...extra]), ...body]);
}

const edits = (sections, only, colour = '*', shade = (n, q) => LOUD[q - 1]) => sections.map((s, i) => [s, i + 1]).filter(([s]) => only(s)).map(([s, n]) => `${ID} ${colour} ${s.name} ` + s.slots.map(q => q.toString(16) + '=' + shade(n, q).toString(16)).join(' ')).join('\n') + '\n';

// the sections a section file names, with their slots
function sectionsOf(path) {
  const b = readFileSync(path), names = [...Array(b[5]).keys()].map(i => b.toString('latin1', 8 + 16 * i, 24 + 16 * i).replace(/\0.*/, ''));
  const pairs = [...Array(b[6]).keys()].map(k => [b[8 + 16 * b[5] + 2 * k], b[9 + 16 * b[5] + 2 * k]]);
  return names.map((name, i) => ({name, slots: pairs.filter(([s]) => s === i + 1).map(([, slot]) => slot)}));
}

// moves of hers for a measuring run, which draws none of its frames
const MOVES = ['5LP', '5MP', '5HP', '5LK', '5MK', '5HK', '2LP', '2MP', '2HP', '2LK', '2MK', '2HK', '236+LP', '236+MP', '236+HP', '214+LK', '214+MK', '214+HK', '236+PP', '214+PP'];

function files(disc, out, installed) {
  const D = open(ID, disc), body = new Set();
  for (let k = 0; k < D.sprites; k++) for (const p of D.parts(k)) if (lineOf(p) === 0) body.add(p.no);
  const sections = [];
  for (let q = 0; q < PATCHES; q++) for (const [a, b] of GROUPS) sections.push({name: `patch${q}-${a}`, slots: SLOTS.filter(s => s >= a && s <= b)});
  const cells = [...body].sort((a, b) => a - b).map(no => {
    const c = D.cell(no), lab = new Uint8Array(c.w * c.h);
    for (let i = 0; i < lab.length; i++) lab[i] = patternAt(no, i, c.raw[i >> 1] >> (i & 1) * 4 & 15);
    return {no, w: c.w, h: c.h, hash: fnv(c.raw), lab};
  });
  const write = (folder, bytes) => { mkdirSync(join(out, folder), {recursive: true}); writeFileSync(join(out, folder, `PL${ID}.SEC`), bytes); };
  write('pattern', sec(sections, cells));
  // every other cell not the one labelled, and the same cells left out
  write('foreign', sec(sections, cells.map(c => c.no % 2 ? c : {...c, hash: c.hash ^ 1})));
  write('fewer', sec(sections, cells.filter(c => c.no % 2)));
  writeFileSync(join(out, 'edits.txt'), edits(sections, () => true));
  for (const c of ['0', '1']) writeFileSync(join(out, `edits-${c}.txt`), edits(sections, () => true, c));
  writeFileSync(join(out, 'edits-one.txt'), edits(sections, s => s === sections[ONE - 1], '0', () => GREEN));
  writeFileSync(join(out, 'edits-each.txt'), edits(sections, () => true, '0', each));
  if (existsSync(installed)) writeFileSync(join(out, 'edits-installed.txt'), edits(sectionsOf(installed), () => true));
  writeFileSync(join(out, 'jobs.txt'), ['MVC2MJOB 1', `CHAR\t${ID.toLowerCase()}\tStorm`, ...MOVES.map((m, i) => `JOB\tmove${i}\tNORM\t${m}\tauto\tclose`), ''].join('\n'));
  // the largest cell of the sprite ALONE that the stance's other sprites show too: labelled `cell`, or `other` with
  // ALONE's part of it labelled `cell`
  const two = [{name: 'cell', slots: SLOTS}, {name: 'other', slots: SLOTS}];
  const [part, no] = D.parts(ALONE).filter(p => lineOf(p) === 0 && IDLE.some(k => k !== ALONE && D.parts(k).some(q => q.no === p.no)))
    .sort((a, b) => b.w * b.h - a.w * a.h).map(p => [p.place, p.no])[0];
  const one = cells.find(c => c.no === no), all = n => new Uint8Array(one.lab.length).fill(n);
  write('cell', sec(two, [{...one, lab: all(1)}]));
  write('own', sec(two, [{...one, lab: all(2)}], [{sprite: ALONE, part, lab: all(1)}]));
  writeFileSync(join(out, 'edits-cell.txt'), edits(two, s => s.name === 'cell', '0'));
  // the disc with the palette itself changed: in all six colours, and in the first alone
  for (const [folder, sets] of [['disc', [0, 1, 2, 3, 4, 5]], ['disc-0', [0]]]) {
    const to = join(out, folder), name = `PL${ID}_DAT.BIN`;
    rmSync(to, {recursive: true, force: true});
    mkdirSync(to, {recursive: true});
    for (const f of readdirSync(disc, {withFileTypes: true})) {
      if (!f.isFile() || f.name.toUpperCase() === name) continue;
      try { linkSync(join(disc, f.name), join(to, f.name)); } catch { copyFileSync(join(disc, f.name), join(to, f.name)); }
    }
    // the body's line of those colours, wherever the file's palettes hold it: her lightning's glow ends on a copy
    const b = Buffer.from(readFileSync(join(disc, name))), colours = b.readUInt32LE(8), end = b.readUInt32LE(12);
    const slots = at => b.subarray(at + 2, at + 32).toString('hex'), lines = sets.map(set => slots(colours + 256 * set));
    for (let at = colours; at + 32 <= end; at += 32) if (lines.includes(slots(at))) for (const s of SLOTS) b.writeUInt16LE(LOUD[s - 1], at + 2 * s);
    writeFileSync(join(to, name), b);
  }
  console.log(`${cells.length} body cells labelled by the pattern; cell ${no} for the exception, sprite ${ALONE} part ${part}`);
}

// ---- the shots

const cache = new Map();
function shot(path) {
  const b = readFileSync(path), w = b.readInt32LE(18), h = Math.abs(b.readInt32LE(22)), n = b.readUInt16LE(28) / 8;
  return {b, at: b.readUInt32LE(10), w, h, n, up: b.readInt32LE(22) > 0, row: Math.ceil(w * n / 4) * 4};
}
const names = dir => readdirSync(dir).filter(f => /^shot_\d+\.bmp$/.test(f)).map(f => +f.match(/\d+/)[0]).sort((a, b) => a - b);

const PX = 5 / 3, PY = 15 / 7;      // a sprite's pixel on the screen, in a fight seen from the usual distance
const rgb = c => ((c >> 8 & 15) << 16 | (c >> 4 & 15) << 8 | c & 15) * 17, halved = c => c >> 1 & 0x777;
const slotOf = new Map(LOUD.map((c, i) => [rgb(c), i + 1])), slotDark = new Map(LOUD.map((c, i) => [rgb(halved(c)), i + 1]));
const at = (s, x, y) => { const i = s.at + (s.up ? s.h - 1 - y : y) * s.row + x * s.n; return s.b[i + 2] << 16 | s.b[i + 1] << 8 | s.b[i]; };

// the pixels that are not 0 in a picture: how many, and their box
function box(w, h, v) {
  const o = {n: 0, x: w, y: h};
  let x1 = -1, y1 = -1;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if (v(x, y)) { o.n++; o.x = Math.min(o.x, x); o.y = Math.min(o.y, y); x1 = Math.max(x1, x); y1 = Math.max(y1, y); }
  return {...o, w: x1 - o.x + 1, h: y1 - o.y + 1};
}

// Which of her sprites a shot shows, and where: s is a shot of her in the LOUD colours, which tell the slot of each of
// her pixels, all of one sprite and with nothing before it. Gives the section the pattern has for a pixel of the shot,
// worked out from the character file alone: a list, as a pixel at the edge of two of the sprite's may be of either
function finder(disc) {
  const D = open(ID, disc), all = [];
  for (let k = 0; k < D.sprites; k++) {
    const p = sprite(D, k), v = p && ((x, y) => p.part[y * p.w + x] < 0 ? 0 : p.px[y * p.w + x] & 15);
    if (p) all.push({k, p, v, b: box(p.w, p.h, v)});
  }
  return s => {
    const slots = new Uint8Array(s.w * s.h);
    for (let y = 0; y < s.h; y++) for (let x = 0; x < s.w; x++) slots[y * s.w + x] = slotOf.get(at(s, x, y)) ?? 0;
    const q = box(s.w, s.h, (x, y) => slots[y * s.w + x]);
    const place = (t, flip, ox, oy, x, y) => {
      const c = Math.floor((x + .5 - ox) / PX), r = Math.floor((y + .5 - oy) / PY);
      return c < 0 || r < 0 || c >= t.b.w || r >= t.b.h ? -1 : (t.b.y + r) * t.p.w + t.b.x + (flip ? t.b.w - 1 - c : c);
    };
    let best = {bad: Infinity};
    for (const t of all) if (Math.abs(t.b.w * PX - q.w) < 2 && Math.abs(t.b.h * PY - q.h) < 2) for (let i = 0; i < 128; i++) {
      const ox = q.x - .5 + ((i & 7) + .5) / 8, oy = q.y - .5 + ((i >> 3 & 7) + .5) / 8, flip = i >> 6;
      let bad = 0;
      for (let y = q.y; y < q.y + q.h && bad < best.bad; y++) for (let x = q.x; x < q.x + q.w; x++) {
        const n = place(t, flip, ox, oy, x, y);
        bad += (n < 0 || t.p.part[n] < 0 ? 0 : t.p.px[n] & 15) !== slots[y * s.w + x];
      }
      if (bad < best.bad) best = {bad, t, flip, ox, oy};
    }
    if (!(best.bad <= q.n / 500)) return null;
    const {t, flip, ox, oy} = best;
    return {k: t.k, sections: (x, y) => [[0, 0], [-.07, 0], [.07, 0], [0, -.07], [0, .07]].map(([a, b]) => {
      const n = place(t, flip, ox + a, oy + b, x, y);
      if (n < 0 || t.p.part[n] < 0) return 0;
      const no = t.p.parts[t.p.part[n]].no;
      return patternAt(no, D.cell(no).order[t.p.at[n]], t.p.px[n] & 15);
    })};
  };
}

function check(root) {
  const {pairs, frames, disc} = JSON.parse(readFileSync(join(root, 'checks.json'), 'utf8'));
  // the pixels two runs differ in, shot by shot; from and to: frames; skip: a box [x0, y0, x1, y1] that does not count
  const diffs = (a, b, from = 0, to = Infinity, skip = null) => {
    const key = [a, b, skip].join('|');
    if (!cache.has(key)) {
      const out = [];
      const x = names(join(root, a)), y = names(join(root, b));
      if (!x.length || x.join() !== y.join()) throw Error(`${a} has ${x.length} shots, ${b} ${y.length}`);
      for (const f of x) {
        const p = shot(join(root, a, `shot_${f}.bmp`)), q = shot(join(root, b, `shot_${f}.bmp`));
        let n = 0;
        if (p.b.length !== q.b.length) n = -1;
        else {
          if (skip) for (const s of [p, q]) for (let y = skip[1]; y < skip[3]; y++) { const r = s.at + (s.up ? s.h - 1 - y : y) * s.row; s.b.fill(0, r + skip[0] * s.n, r + skip[2] * s.n); }
          if (!p.b.equals(q.b)) for (let i = p.at; i < p.b.length; i += p.n) n += p.b[i] !== q.b[i] || p.b[i + 1] !== q.b[i + 1] || p.b[i + 2] !== q.b[i + 2];
        }
        out.push([f, n]);
      }
      cache.set(key, out);
    }
    return cache.get(key).filter(([f]) => f >= from && f <= to);
  };
  // the pixels of a run's shot that have one of the edited colours, whole or halved
  const count = (run, f, dark) => {
    const s = shot(join(root, run, `shot_${f}.bmp`)), half = v => v >> 1 & 7;
    const want = new Set(LOUD.map(c => [c >> 8 & 15, c >> 4 & 15, c & 15].map(v => (dark ? half(v) : v) * 17)).map(([r, g, b]) => r << 16 | g << 8 | b));
    let n = 0;
    for (let i = s.at; i < s.b.length; i += s.n) n += want.has(s.b[i + 2] << 16 | s.b[i + 1] << 8 | s.b[i]);
    return n;
  };
  const say = (check, ok, text) => console.log(JSON.stringify({check, ok, text}));
  const tell = d => { const bad = d.filter(([, n]) => n); return bad.length ? `${bad.length} of ${d.length} shots differ: ` + bad.slice(0, 6).map(([f, n]) => `${f} (${n < 0 ? 'size' : n + ' pixels'})`).join(', ') : `${d.length} shots equal`; };
  for (const p of pairs) {
    try {
      if (p.kind === 'same') { const d = diffs(p.a, p.b, p.from, p.to, p.skip); say(p.check, d.length > 0 && d.every(([, n]) => n === 0), `${p.a} and ${p.b}: ${tell(d)}`); }
      else if (p.kind === 'differ') { const d = diffs(p.a, p.b, p.from, p.to), n = d.filter(([, k]) => k).length; say(p.check, n >= (p.least ?? 1), `${p.a} and ${p.b}: ${n} of ${d.length} shots differ, ${p.least ?? 1} or more must`); }
      else if (p.kind === 'log') {
        // the fifth number is of the game's stack, whose leavings are the host's own
        const [x, y] = [p.a, p.b].map(r => readFileSync(join(root, r, p.file), 'utf8').split(/\r?\n/).filter(l => l && l[0] !== '#').map(l => l.split(' ').filter((v, i) => i !== 4).join(' ')));
        const at = x.findIndex((l, i) => l !== y[i]);
        say(p.check, x.length >= p.least && x.length === y.length && at < 0, `${p.a} and ${p.b}: ` + (at < 0 && x.length === y.length ? `${x.length} frames' states equal, ${p.least} or more must be` : `${x.length} and ${y.length} frames, the first that differs: ${at < 0 ? 'none' : x[at]}`));
      }
      else if (p.kind === 'colour') {
        // b: the same pixels of the run without edits, whose backgrounds may have a halved colour by chance
        const n = frames[p.frames].map(f => count(p.a, f, p.dark) - (p.b ? count(p.b, f, p.dark) : 0));
        say(p.check, n.every(v => p.none ? v === 0 : v >= 100), `${p.a} at ${frames[p.frames].join(' ')}: ${n.join(' ')} pixels in ${p.dark ? 'halved ' : ''}edited colours${p.b ? ' more than ' + p.b : ''}, ${p.none ? 'none may be' : '100 or more must be'}`);
      }
      else if (p.kind === 'where') {
        // a: a run with sections coloured, plain: without, slots: with the LOUD palette on the disc
        const find = finder(disc), shade = new Map(), seen = new Map(), found = [], open = r => f => shot(join(root, r, `shot_${f}.bmp`));
        const [A, B, S] = [p.a, p.plain, p.slots].map(open);
        for (const n of p.each ? [...Array(PATCHES * GROUPS.length).keys()].map(i => i + 1) : [ONE]) { shade.set(n, rgb(p.each ? each(n) : GREEN)); seen.set(n, 0); }
        let wrong = 0, first = '';
        for (const f of frames.alone) {
          const s = S(f), a = A(f), b = B(f), her = find(s);
          if (!her) throw Error(`shot ${f} of ${p.slots}: none of her sprites is the one it shows`);
          found.push(her.k);
          for (let y = 0; y < s.h; y++) for (let x = 0; x < s.w; x++) {
            const c = at(a, x, y), any = her.sections(x, y);
            if (any[0] && !slotOf.has(at(s, x, y))) continue;       // under a spark of the hit
            if (any.some(n => c === (shade.get(n) ?? at(b, x, y)))) { if (shade.get(any[0]) === c) seen.set(any[0], seen.get(any[0]) + 1); }
            else { wrong++; first ||= `, the first at ${x},${y} of shot ${f}`; }
          }
        }
        // in every shot: only on her, and only at the slots of a section that is coloured. Where a glow over her comes
        // out white, whatever her colour, the disc's palette cannot tell
        let off = 0, shots = 0;
        for (const f of names(join(root, p.a))) {
          const a = A(f), b = B(f), s = S(f);
          let any = 0;
          for (let y = 0; y < s.h; y++) for (let x = 0; x < s.w; x++) if (at(a, x, y) !== at(b, x, y)) {
            const c = at(s, x, y), slot = slotOf.get(c) ?? slotDark.get(c), [lo, hi] = p.each ? [1, 15] : GROUPS[(ONE - 1) % GROUPS.length];
            any = 1;
            off += slot ? slot < lo || slot > hi : c === at(b, x, y) && c !== 0xffffff;
          }
          shots += any;
        }
        say(p.check, !wrong && !off && [...seen.values()].every(n => n > 0), `${p.a} at ${frames.alone.join(' ')}, her sprites ${found.join(' ')}: ${[...seen.values()].join(' ')} pixels in the colour of their section, ${wrong} not as their section has them${first}; ${shots} shots differ from ${p.plain}, ${off} pixels of them where no such section is`);
      }
      else if (p.kind === 'read') {
        const l = readFileSync(join(root, p.a, 'cfg', 'mvc2.log'), 'utf8').split(/\r?\n/).filter(l => l.includes('sections: ')).map(l => l.replace(/^\[\d+\] /, ''));
        say(p.check, l.length === 1 && /PL2A\.SEC: \d+ sections/.test(l[0]), `${p.a}: ` + (l.join('; ') || 'no section file was read'));
      }
      else if (p.kind === 'peak') {
        const [x, y] = [p.a, p.b].map(r => +readFileSync(join(root, r, 'peak.txt'), 'utf8')), done = r => readFileSync(join(root, r, 'results.txt'), 'utf8').split('\n').filter(l => l.startsWith('RES\t')).length;
        const jobs = [p.a, p.b].map(done), ok = x > 0 && y > 0 && y - x <= p.most && jobs.every(n => n === MOVES.length);
        say(p.check, ok, `${p.a} and ${p.b}: ${MOVES.length} moves measured, ` + (ok ? `the memory at most ${p.most} MB more` : `${jobs.join(' and ')} of them have a result, ${x} and ${y} MB at the most, ${p.most} MB more may be`));
      }
      else if (p.kind === 'some') {
        // where the cell's own labels show: some shots as `all` has them, some as `none` has them, no other
        const all = diffs(p.all, p.a), none = diffs(p.none, p.a), shown = diffs(p.all, p.none).filter(([, n]) => n).map(([f]) => f);
        const zero = (d, f) => d.find(([g]) => g === f)[1] === 0;
        const as = shown.filter(f => zero(all, f)).length, not = shown.filter(f => zero(none, f)).length;
        const rest = none.filter(([f, n]) => n && !shown.includes(f)).length;
        say(p.check, as > 0 && not > 0 && as + not === shown.length && rest === 0, `${shown.length} shots show the cell: ${as} with the sprite's own labels, ${not} with the cell's`);
      }
    } catch (e) { say(p.check, false, String(e.message ?? e)); }
  }
}

const [what, a, b, c] = process.argv.slice(2);
if (what === 'files' && c) files(a, b, c);
else if (what === 'check' && a && existsSync(a)) check(a);
else { console.error('node sections_test.mjs files DISC OUT SEC | check RUNS'); process.exitCode = 2; }
