// The palette sections of a fighter's sprites (format.md).
//   node sections.mjs build NAME [OUT.sec]           the section file, from every group's source
//   node sections.mjs check NAME [GROUP]             what is undecided, unconfirmed or looks wrong
//   node sections.mjs seed NAME GROUP [PICTURES]     proposals for a group's pictures from labelled ones
//   node sections.mjs set NAME GROUP PICTURE SECTION "x,y x0-x1,y ..." [--own]   give single pixels a
//                                                    section; --own: in this picture alone
//   node sections.mjs confirm NAME GROUP PICTURES    a person has looked at them: the proposals stand
//   node sections.mjs groups NAME                    storm/groups.json again, from the animations
// NAME is a folder here (storm), GROUP a group's name or its number, PICTURES sprite numbers with commas.
// --disc DIR reads the character file from another folder, --dir DIR the sources (build writes its file
// there too), --hidden lists every pixel that no picture shows (build).
import {readFileSync, writeFileSync, existsSync, readdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {discFolder, lineOf, open, sprite} from './dat.mjs';

const HERE = fileURLToPath(new URL('.', import.meta.url)).replaceAll('\\', '/');
const NONE = 0, OPEN = -1, NOTHING = -2; // labels: no section, not decided yet, no body pixel; from 1 on the sections

// '2-8' or 'a-f' or '2,4-6': hex slots as a mask of bits
export function slotMask(text) {
  let m = 0;
  for (const r of text.split(',')) {
    const [a, b = a] = r.split('-').map(v => parseInt(v, 16));
    if (!(a >= 0 && b <= 15 && a <= b)) throw Error('Slots ' + text + ': write them as 2-8 or a-f');
    for (let i = a; i <= b; i++) m |= 1 << i;
  }
  return m;
}

// ---- A fighter: its character file, its sections, its pictures and what the sources say of them

// lazy: only the pictures asked for are put together and painted, with those that show a cell of theirs (need).
// What they show is the same; a mistake in a source they have nothing to do with goes unnoticed
// (every other use of the sources, and check without a group, finds it).
export function load(name, {disc, dir} = {}, lazy = false) {
  dir = (dir ?? HERE + name).replaceAll('\\', '/').replace(/\/*$/, '/');
  const conf = JSON.parse(readFileSync(dir + 'sections.json', 'utf8'));
  const sections = conf.sections.map(s => ({...s, mask: slotMask(s.slots)}));
  const F = {name, dir, conf, sections, line: conf.line ?? 0, D: open(conf.id, disc), disc: disc ?? discFolder(), sprites: new Map(), labelled: new Map(), lazy};
  F.number = new Map([['none', NONE], ...sections.map((s, i) => [s.name, i + 1])]);
  F.names = ['none', ...sections.map(s => s.name)];
  F.any = sections.reduce((m, s) => m | s.mask, 0); // the slots some section may show
  F.groups = existsSync(dir + 'groups.json') ? JSON.parse(readFileSync(dir + 'groups.json', 'utf8')) : {groups: {}, animations: {}};
  findPictures(F);
  mapGroups(F);
  readSources(F);
  return F;
}

function mapGroups(F) { F.groupOf = new Map(Object.entries(F.groups.groups).flatMap(([g, q]) => q.pictures.map(k => [k, g]))); } // picture -> its group

export function spriteOf(F, k) {
  if (!F.sprites.has(k)) F.sprites.set(k, sprite(F.D, k, F.line));
  return F.sprites.get(k);
}

// The sprites that show the fighter's line, and for each the picture that stands for it: sprites made
// of the same cells in the same places, or all of them mirrored or shifted, are one picture. The one
// that shows the most of its pixels stands for the others. A copy that shows pixels a section may have
// and that are covered in that one (by an effect, or a cell now in front) is a picture too.
function findPictures(F) {
  const kinds = new Map(), kindOf = new Map(); // kindOf: sprite -> the sprites that may be one picture with it
  // most are made of cells no other is made of: those need no comparing of places
  const body = new Map(), cells = new Map(); // sprite -> its parts of the line; their cells -> how many sprites have just those
  for (let k = 0; k < F.D.sprites; k++) {
    const parts = F.D.parts(k).filter(p => lineOf(p) === F.line);
    if (!parts.length) continue;
    const nos = parts.map(p => p.no).join();
    body.set(k, [parts, nos]);
    cells.set(nos, (cells.get(nos) ?? 0) + 1);
  }
  for (const [k, [parts, nos]] of body) {
    if (cells.get(nos) === 1) { kinds.set(k, [k]); kindOf.set(k, kinds.get(k)); continue; }
    const x0 = Math.min(...parts.map(p => p.x)), y0 = Math.min(...parts.map(p => p.y));
    const x1 = Math.max(...parts.map(p => p.x + p.w)), y1 = Math.max(...parts.map(p => p.y + p.h));
    const key = [0, 1, 2, 3].map(f => parts.map(p => [f & 2 ? x1 - p.x - p.w : p.x - x0, f & 1 ? y1 - p.y - p.h : p.y - y0, p.attr >> 14 & 3 ^ f, p.no].join()).join(' ')).sort()[0];
    if (!kinds.has(key)) kinds.set(key, []);
    kinds.get(key).push(k);
    kindOf.set(k, kinds.get(key));
  }
  F.kindOf = kindOf;
  F.picture = new Pictures(F); // sprite -> the picture that stands for it
  F.near = new Map(); // a copy -> all pictures made of the same cells in the same places, the one that stands for it first
  if (F.lazy) return;
  F.pictures = [];
  for (const list of kinds.values()) F.pictures.push(...settle(F, list));
  F.pictures.sort((a, b) => a - b);
}
// sprite -> picture, where a sprite of a lazy load gets its picture when it is first asked for
class Pictures extends Map {
  constructor(F) { super(); this.F = F; }
  has(k) { return this.F.kindOf.has(k); }
  get(k) {
    if (!super.has(k) && this.has(k)) settle(this.F, this.F.kindOf.get(k));
    return super.get(k);
  }
}
// The pictures among sprites made of the same cells in the same places
function settle(F, list) {
  if (list.length === 1) { F.picture.set(list[0], list[0]); return list; }
  const count = new Map(list.map(k => [k, spriteOf(F, k).part.reduce((n, p) => n + (p >= 0), 0)]));
  let best = list[0];
  for (const k of list) if (count.get(k) > count.get(best)) best = k;
  const chosen = [best], sees = new Map(list.map(k => [k, cellPixels(F, k)])), seen = new Set(sees.get(best));
  for (;;) {
    const [k, n] = list.map(k => [k, [...sees.get(k)].filter(q => !seen.has(q)).length]).reduce((a, b) => b[1] > a[1] ? b : a);
    if (!n) break;
    chosen.push(k);
    for (const q of sees.get(k)) seen.add(q);
  }
  for (const k of list) {
    const near = chosen.map(c => [c, c === k ? Infinity : [...sees.get(k)].filter(q => sees.get(c).has(q)).length]).sort((a, b) => b[1] - a[1]).map(([c]) => c);
    F.picture.set(k, near[0]);
    if (near[0] !== k) F.near.set(k, near);
  }
  return chosen;
}
// The pixels of cells a sprite shows that some section may have, each as one number
const pixelId = (s, t) => s.parts[s.part[t]].no * 65536 + s.at[t];
function cellPixels(F, k) {
  const s = spriteOf(F, k), out = new Set();
  for (let t = 0; t < s.at.length; t++) if (s.part[t] >= 0 && F.any >> (s.px[t] & 15) & 1) out.add(pixelId(s, t));
  return out;
}

// Read every group's source, paint its pictures and hand the paint to the cells
export function readSources(F) {
  F.sources = new Map(); // group -> its file's contents
  F.entry = new Map(); // picture -> {group, entry, and what paint makes of it}
  F.labelled.clear();
  for (const file of readdirSync(F.dir).filter(f => /^\d{4}-.*\.json$/.test(f)).sort()) {
    const group = file.slice(0, -5);
    let data;
    try { data = JSON.parse(readFileSync(F.dir + file, 'utf8')); } catch (e) { throw Error(file + ': ' + e.message); }
    F.sources.set(group, data);
    for (const [key, entry] of Object.entries(data.pictures)) {
      const k = Number(key);
      if (!F.picture.has(k)) throw Error(file + ': sprite ' + key + ' does not show the body');
      if (!F.lazy) refuseCopy(F, k, group);
      if (F.entry.has(k)) throw Error('Picture ' + key + ' is in both ' + F.entry.get(k).group + ' and ' + group);
      F.entry.set(k, {group, entry});
    }
  }
  paintCells(F);
  if (!F.lazy) refuseSet(F);
}
function refuseCopy(F, k, group) {
  const of = F.picture.get(k);
  if (of !== k) throw Error(group + '.json: sprite ' + k + ' is a copy of picture ' + of + ': label that one');
}

// The cells' labels from all pictures. A cell that two pictures label differently is a conflict; a
// proposal counts only where no picture has decided, and a group has one proposal for a cell's pixel:
// its first picture's. What a picture says for itself alone ("own") says nothing about the cell.
export function paintCells(F) {
  F.cells = new Map(); // cell -> {sec, pic: decided, and by which picture; guess: group -> proposed}
  F.conflicts = [];
  F.labelled.clear();
  F.alone = new Map();
  F.painted = new Set(); // the cells with the labels of all pictures, in a lazy load
  if (!F.lazy) paintEntries(F, F.entry, () => true);
}
// A lazy load's part of that: the cells of these sprites, from every picture that shows one of them
export function need(F, pictures) {
  if (!F.lazy) return;
  const fresh = new Set();
  for (const k of pictures) for (const p of F.D.parts(k)) if (lineOf(p) === F.line && !F.painted.has(p.no)) fresh.add(p.no);
  if (!fresh.size) return;
  F.showing ??= new Map([...F.entry.keys()].map(k => [k, F.D.parts(k).filter(p => lineOf(p) === F.line).map(p => p.no)]));
  paintEntries(F, [...F.entry].filter(([k]) => F.showing.get(k).some(no => fresh.has(no))), no => fresh.has(no));
  for (const no of fresh) F.painted.add(no);
  refuseSet(F, new Set([...pictures].flatMap(k => F.kindOf.get(k) ?? [])));
}
function paintEntries(F, entries, wanted) {
  for (const [k, e] of entries) {
    if (F.lazy && !e.own) refuseCopy(F, k, e.group);
    if (!F.lazy || !e.own) Object.assign(e, paint(F, k, e.entry, e.group));
  }
  for (const [k, e] of entries) {
    const s = spriteOf(F, k), want = s.parts.map(p => wanted(p.no));
    for (let t = 0; t < s.at.length; t++) {
      if (s.part[t] < 0 || !want[s.part[t]] || e.own[t] < 0 && e.guess[t] < 0 || e.alone.has(partPixel(F, s, t))) continue;
      const no = s.parts[s.part[t]].no, i = s.at[t];
      if (!F.cells.has(no)) {
        const n = F.D.cell(no).px.length;
        F.cells.set(no, {sec: new Int8Array(n).fill(OPEN), pic: new Uint16Array(n), guess: new Map()});
      }
      const c = F.cells.get(no);
      if (e.own[t] >= 0) {
        if (c.sec[i] < 0) { c.sec[i] = e.own[t]; c.pic[i] = k; }
        else if (c.sec[i] !== e.own[t]) F.conflicts.push({cell: no, i, k: c.pic[i], sec: c.sec[i], k2: k, t2: t, sec2: e.own[t]});
      } else {
        if (!c.guess.has(e.group)) c.guess.set(e.group, new Int8Array(c.sec.length).fill(OPEN));
        const guess = c.guess.get(e.group);
        if (guess[i] < 0) guess[i] = e.guess[t];
      }
    }
  }
}

// A sprite's pixel by its part, counted among the body's parts, and its place in the cell: the same number
// in every sprite that is the same picture, mirrored or shifted or with an effect in the list. A cell may be
// in a picture twice, so the cell's number would not do.
function partPixel(F, s, t) {
  if (!s.nth) { let n = 0; s.nth = s.parts.map(p => lineOf(p) === F.line ? n++ : -1); }
  return s.nth[s.part[t]] * 65536 + s.at[t];
}
// What holds for a sprite alone ("own"): partPixel -> {n: the section, of: the picture that says it};
// undefined if nothing does. That is what its picture says. A copy can also show a pixel that is covered in
// its picture, and that no source of its own can name: there it follows the picture of the same cells in the
// same places that shows it. Where none does, because the cell is there twice, and nothing else decides the
// cell's pixel, it takes what one of them says of that pixel at the other place.
function aloneIn(F, k) {
  if (F.alone.has(k)) return F.alone.get(k);
  need(F, [k]);
  const out = new Map(), say = (q, n, of) => out.set(q, {n, of}), of = F.picture.get(k), near = F.near.get(k) ?? [of];
  const own = near.filter(p => F.entry.get(p)?.alone.size);
  if (own.length) {
    for (const [q, n] of F.entry.get(of)?.alone ?? []) say(q, n, of);
    if (of !== k) {
      const s = spriteOf(F, k);
      for (let t = 0; t < s.at.length; t++) {
        if (s.part[t] < 0 || !(F.any >> (s.px[t] & 15) & 1)) continue;
        const q = partPixel(F, s, t), at = near.find(p => partPixels(F, p).has(q)), c = F.cells.get(s.parts[s.part[t]].no);
        if (at === of) continue;
        if (at !== undefined) { const n = F.entry.get(at)?.alone.get(q); if (n >= 0) say(q, n, at); continue; }
        if (c?.sec[s.at[t]] >= 0 || proposed(c, s.at[t]) >= 0) continue;
        for (const p of own) {
          const twin = [...partPixels(F, p)].find(([v, id]) => id === pixelId(s, t) && F.entry.get(p).alone.has(v));
          if (twin) { say(q, F.entry.get(p).alone.get(twin[0]), p); break; }
        }
      }
    }
  }
  const r = out.size ? out : undefined;
  F.alone.set(k, r);
  return r;
}
// The pixels a sprite shows that some section may have: partPixel -> pixelId
function partPixels(F, k) {
  const s = spriteOf(F, k);
  if (!s.shows) {
    s.shows = new Map();
    for (let t = 0; t < s.at.length; t++) if (s.part[t] >= 0 && F.any >> (s.px[t] & 15) & 1) s.shows.set(partPixel(F, s, t), pixelId(s, t));
  }
  return s.shows;
}

// How many sprites, from the first on, the game loads once as a set (src/sprite.c, sprite_set_load). The
// table is in the checkout of these tools, or in the one the character file is from.
function setCount(F) {
  if (F.set !== undefined) return F.set;
  const at = [HERE + '../../', F.disc.replaceAll('\\', '/').replace(/\/*$/, '/') + '../../../'].map(r => r + 'src/spr_tbl.src'), path = at.find(p => existsSync(p));
  if (!path) throw Error('An "own" needs src/spr_tbl.src, which says how many sprites the game loads as a set: not in ' + at.join(' nor in '));
  const table = readFileSync(path, 'latin1').match(/^_spr_set_cnt_tbl:\s*((?:\.DATA\.W[ \t]+[\d, \t]+\s*)+)/m)?.[1].match(/\d+/g), n = table?.[parseInt(F.conf.id, 16)];
  if (n === undefined) throw Error(path + ': no spr_set_cnt_tbl for character ' + F.conf.id);
  return F.set = +n;
}
// Those sprites' cells are loaded once for all of them: none can have labels of its own
function refuseSet(F, sprites = F.picture.keys()) {
  for (const k of sprites) {
    const alone = aloneIn(F, k);
    if (!alone || k >= setCount(F)) continue;
    const s = spriteOf(F, k), t = s.part.findIndex((p, t) => p >= 0 && alone.has(partPixel(F, s, t))), of = t >= 0 && alone.get(partPixel(F, s, t)).of;
    if (t >= 0) throw Error(F.entry.get(of).group + ' picture ' + of + ': no "own" here: sprite ' + k + ' shows it at ' + t % s.w + ',' + (t / s.w | 0) + ', and the game loads the sprites 0 to ' + (setCount(F) - 1) + ' once, as a set');
  }
}

// Every pixel of any sprite: its label, and where it comes from: 1 decided by this picture's own
// source ("own" holds for its copies too), 2 carried from a picture that shows the same cell, 3 only proposed, 4 only proposed, and by
// another group than the picture's. So the pictures of a group never show a cell's pixel in two ways,
// but where they decide so themselves.
export function labels(F, k) {
  if (F.labelled.has(k)) return F.labelled.get(k);
  need(F, [k]);
  const s = spriteOf(F, k), e = F.entry.get(k), group = e?.group ?? F.groupOf.get(F.picture.get(k)), alone = aloneIn(F, k);
  const lab = new Int8Array(s.at.length).fill(NOTHING), from = new Uint8Array(s.at.length);
  for (let t = 0; t < lab.length; t++) {
    if (s.part[t] < 0) continue;
    if (!(F.any >> (s.px[t] & 15) & 1)) { lab[t] = NONE; continue; }
    const c = F.cells.get(s.parts[s.part[t]].no), i = s.at[t];
    const mine = alone?.get(partPixel(F, s, t))?.n ?? e?.own[t];
    if (mine >= 0) { lab[t] = mine; from[t] = 1; }
    else if (c?.sec[i] >= 0) { lab[t] = c.sec[i]; from[t] = 2; }
    else if (c?.guess.get(group)?.[i] >= 0) { lab[t] = c.guess.get(group)[i]; from[t] = 3; }
    else { lab[t] = proposed(c, i); from[t] = lab[t] >= 0 ? 4 : 0; }
  }
  const r = {lab, from};
  F.labelled.set(k, r);
  return r;
}
// What the first group with a proposal for a cell's pixel proposes
function proposed(c, i) {
  for (const guess of c?.guess.values() ?? []) if (guess[i] >= 0) return guess[i];
  return OPEN;
}

// ---- One picture's source: fill, poly, rows, fix, own, in that order, the later over the earlier

const numbers = (F, name, where) => {
  if (!F.number.has(name)) throw Error(where + ': no section ' + name);
  return F.number.get(name);
};
// 'x,y x0-x1,y x0-x1,y0-y1': pixels and boxes of pixels, ends included
function boxes(text, where) {
  return text.trim().split(/\s+/).map(p => {
    const m = p.match(/^(\d+)(?:-(\d+))?,(\d+)(?:-(\d+))?$/);
    if (!m) throw Error(where + ': write pixels as x,y or x0-x1,y, not ' + p);
    return [+m[1], +(m[2] ?? m[1]), +m[3], +(m[4] ?? m[3])];
  });
}

const boxText = (x0, x1, y0, y1) => x0 + (x1 > x0 ? '-' + x1 : '') + ',' + y0 + (y1 > y0 ? '-' + y1 : '');
// What a box of pixels has in it, for a message: the body's slots there
function slotsAt(s, x0, x1, y0, y1) {
  if (x0 >= s.w || y0 >= s.h) return 'outside the picture, which is ' + s.w + 'x' + s.h;
  const slots = new Set();
  for (let y = y0; y <= Math.min(y1, s.h - 1); y++) for (let x = x0; x <= Math.min(x1, s.w - 1); x++) if (s.part[y * s.w + x] >= 0) slots.add(s.px[y * s.w + x] & 15);
  return slots.size ? 'slot ' + [...slots].sort((a, b) => a - b).map(v => v.toString(16)).join(' ') : 'no body there';
}

// own, guess and agreed: the picture's labels; alone: those of the source's "own", by partPixel; under: what
// the picture would decide without them; idle: a
// line for each fix, and each "own", that paints nothing, and for each fix that lies wholly under an "own"
// and would show something else without it
function paint(F, k, entry, group) {
  const s = spriteOf(F, k), where = group + ' picture ' + k;
  const own = new Int8Array(s.w * s.h).fill(OPEN), guess = new Int8Array(s.w * s.h).fill(OPEN), idle = [];
  for (const key of Object.keys(entry)) if (!['confirmed', 'fill', 'poly', 'rows', 'fix', 'own', 'lone', 'steady', 'proposed'].includes(key)) throw Error(where + ': what is ' + key + '?');
  const maskOf = n => n === NONE ? F.any : F.sections[n - 1].mask;
  const put = (to, n, x, y, mask) => {
    const t = y * s.w + x;
    if (x < 0 || y < 0 || x >= s.w || y >= s.h || s.part[t] < 0 || !(mask >> (s.px[t] & 15) & 1)) return false;
    to[t] = n;
    return true;
  };
  const rows = (to, list) => {
    for (const [name, byRow] of Object.entries(list ?? {})) {
      const n = numbers(F, name, where);
      for (const [y, runs] of Object.entries(byRow)) for (const [a, b] of runs) for (let x = a; x <= b; x++) put(to, n, x, +y, maskOf(n));
    }
  };
  rows(guess, entry.proposed);
  for (const [name, seeds] of entry.fill ?? []) {
    const n = numbers(F, name, where);
    for (const [x, , y] of boxes(seeds, where)) {
      const area = x < s.w ? areaOf(F, s, y * s.w + x, n) : [];
      if (!area.length) throw Error(where + ': ' + name + ' cannot fill from ' + x + ',' + y + ' (' + slotsAt(s, x, x, y, y) + ')');
      for (const t of area) own[t] = n;
    }
  }
  for (const [name, path, slots] of entry.poly ?? []) {
    const n = numbers(F, name, where), mask = maskOf(n) & (slots ? slotMask(slots) : 0xffff);
    for (const [x, y] of polygon(path.trim().split(/\s+/).map(p => p.split(',').map(Number)), s.w, s.h)) put(own, n, x, y, mask);
  }
  rows(own, entry.rows);
  const alone = new Map(), fixes = [], fixed = new Map(); // fixed: partPixel -> what the last fix says there
  let under = own;
  for (const key of ['fix', 'own']) for (const [name, text] of entry[key] ?? []) {
    const n = numbers(F, name, where);
    if (key === 'own' && under === own) under = own.slice();
    for (const [x0, x1, y0, y1] of boxes(text, where)) {
      const painted = [], what = 'the ' + key + ' ' + name + ' at ' + boxText(x0, x1, y0, y1);
      for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) if (put(own, n, x, y, maskOf(n))) {
        painted.push(partPixel(F, s, y * s.w + x));
        (key === 'own' ? alone : fixed).set(painted.at(-1), n);
      }
      if (!painted.length) idle.push(what + ' paints nothing: ' + slotsAt(s, x0, x1, y0, y1));
      else if (key === 'fix') fixes.push({n, what, painted});
    }
  }
  for (const {n, what, painted} of fixes) if (painted.every(q => alone.has(q)) && painted.some(q => fixed.get(q) === n && alone.get(q) !== n)) idle.push(what + ' does nothing: the own ' + [...new Set(painted.map(q => F.names[alone.get(q)]))].join(' and ') + ' of this picture is over it');
  // own: what the picture decides; agreed: the part of it that is a proposal somebody confirmed
  const agreed = new Uint8Array(own.length);
  if (entry.confirmed) for (let t = 0; t < own.length; t++) if (guess[t] >= 0) {
    if (own[t] < 0) { own[t] = guess[t]; agreed[t] = 1; }
    if (under[t] < 0) under[t] = guess[t];
  }
  return {own, guess, agreed, alone, under, idle};
}

// The pixels joined to one side by side, up to the ink, the picture's edge or a slot of another kind.
// A thin section's pixels (the trim) are joined by their corners too. Without a section the kind is
// every slot that shares one with the first pixel's; for NONE too, but its corners don't join.
export function areaOf(F, s, start, n) {
  const ok = m => t => s.part[t] >= 0 && m >> (s.px[t] & 15) & 1;
  if (!(start >= 0 && start < s.part.length) || s.part[start] < 0) return [];
  const kin = n > NONE ? [F.sections[n - 1]] : F.sections.filter(q => q.mask >> (s.px[start] & 15) & 1), mask = kin.reduce((m, q) => m | q.mask, 0);
  if (!ok(mask)(start)) return [];
  return spreadFrom(s, start, ok(mask), n !== NONE && kin.some(q => q.thin));
}
function spreadFrom(s, start, ok, corners, seen = new Uint8Array(s.w * s.h)) {
  const list = [start];
  seen[start] = 1;
  for (let i = 0; i < list.length; i++) {
    const x = list[i] % s.w, y = list[i] / s.w | 0;
    for (let b = -1; b < 2; b++) for (let a = -1; a < 2; a++) {
      if (!a && !b || !corners && a && b || x + a < 0 || x + a >= s.w || y + b < 0 || y + b >= s.h) continue;
      const t = (y + b) * s.w + x + a;
      if (!seen[t] && ok(t)) { seen[t] = 1; list.push(t); }
    }
  }
  return list;
}

// A polygon through the pixels named: the ones the line passes and the ones inside it
function polygon(p, w, h) {
  const out = [];
  for (let i = 0; i < p.length; i++) {
    const [x0, y0] = p[i], [x1, y1] = p[(i + 1) % p.length], n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), 1);
    if (![x0, y0].every(Number.isFinite)) throw Error('A polygon is written "x,y x,y x,y"');
    for (let j = 0; j <= n; j++) out.push([Math.round(x0 + (x1 - x0) * j / n), Math.round(y0 + (y1 - y0) * j / n)]);
  }
  for (let y = 0; y < h; y++) {
    const cross = [];
    for (let i = 0, j = p.length - 1; i < p.length; j = i++) {
      const [a, b] = p[i], [c, d] = p[j];
      if (b > y !== d > y) cross.push(a + (c - a) * (y - b) / (d - b));
    }
    cross.sort((a, b) => a - b);
    for (let c = 0; c + 1 < cross.length; c += 2) for (let x = Math.max(0, Math.ceil(cross[c])); x <= Math.min(w - 1, cross[c + 1]); x++) out.push([x, y]);
  }
  return out;
}

// Labels as rows of runs. A run goes on over pixels its section would not paint, so it is short.
export function toRows(F, s, lab, want = () => true) {
  const out = {};
  for (let n = 0; n < F.names.length; n++) {
    const mask = n ? F.sections[n - 1].mask : F.any, byRow = {};
    for (let y = 0; y < s.h; y++) {
      const runs = [];
      let last = null;
      for (let x = 0; x < s.w; x++) {
        const t = y * s.w + x;
        if (lab[t] === n && F.any >> (s.px[t] & 15) & 1 && s.part[t] >= 0 && want(t)) {
          if (last) last[1] = x; else runs.push(last = [x, x]);
        } else if (s.part[t] >= 0 && mask >> (s.px[t] & 15) & 1) last = null;
      }
      if (runs.length) byRow[y] = runs;
    }
    if (Object.keys(byRow).length) out[F.names[n]] = byRow;
  }
  return out;
}

// A source file's text: one line for each fill, polygon, section's rows, fix and own
export function sourceText(data) {
  const inline = v => Array.isArray(v) ? '[' + v.map(inline).join(', ') + ']' : v && typeof v === 'object' ? '{' + Object.entries(v).map(([k, q]) => JSON.stringify(k) + ': ' + inline(q)).join(', ') + '}' : JSON.stringify(v);
  const pictures = Object.entries(data.pictures).map(([k, e]) => {
    const keys = Object.entries(e).map(([key, v]) => {
      if (Array.isArray(v)) return '      ' + JSON.stringify(key) + ': [' + v.map(q => '\n        ' + inline(q)).join(',') + (v.length ? '\n      ]' : ']');
      if (v && typeof v === 'object') return '      ' + JSON.stringify(key) + ': {' + Object.entries(v).map(([n, q]) => '\n        ' + JSON.stringify(n) + ': ' + inline(q)).join(',') + '\n      }';
      return '      ' + JSON.stringify(key) + ': ' + JSON.stringify(v);
    });
    return '    ' + JSON.stringify(k) + ': {\n' + keys.join(',\n') + '\n    }';
  });
  return '{\n  "pictures": {\n' + pictures.join(',\n') + '\n  }\n}\n';
}
const save = (path, bytes) => { bytes = Buffer.from(bytes); if (!existsSync(path) || !readFileSync(path).equals(bytes)) writeFileSync(path, bytes); };
const saveGroup = (F, group) => save(F.dir + group + '.json', sourceText(F.sources.get(group)));

export function groupOf(F, text) {
  const all = [...new Set([...Object.keys(F.groups.groups), ...F.sources.keys()])];
  const hit = all.includes(text) ? [text] : all.filter(g => g.split('-')[0] === String(text).padStart(4, '0'));
  if (hit.length !== 1) throw Error('No group ' + text + ' in ' + F.dir);
  return hit[0];
}
export const picturesOf = (F, group) => F.groups.groups[group]?.pictures ?? Object.keys(F.sources.get(group).pictures).map(Number);

// A group's file may take labels for a picture only if the group has it and no other group's file does
function mayWrite(F, group, k) {
  if (!picturesOf(F, group).includes(k)) throw Error('Picture ' + k + ' is not in ' + group);
  const at = F.entry.get(k)?.group ?? group;
  if (at !== group) throw Error('Picture ' + k + ' is written in ' + at + '.json: move it to ' + group + '.json first');
}
// The pictures written in another file than their group's, as after a change of the groups
function misplaced(F, only) {
  const out = [];
  if (F.groupOf.size) for (const [k, {group}] of F.entry) {
    const at = F.groupOf.get(k);
    if (at === group || only && only !== at && only !== group) continue;
    out.push('picture ' + k + ' is written in ' + group + '.json, but ' + (at ? 'belongs to ' + at + ': move it to ' + at + '.json' : 'is in no group'));
  }
  return out;
}

// ---- build

// The parts of sprites that show a pixel of which something holds for them alone (aloneIn), by sprite and
// part: {k, place, no, own: [the cell's pixel, its section] ...}
function exceptions(F) {
  const out = [];
  for (const k of [...F.picture.keys()].sort((a, b) => a - b)) {
    const alone = aloneIn(F, k);
    if (!alone) continue;
    const s = spriteOf(F, k), shows = new Set();
    for (let t = 0; t < s.at.length; t++) if (s.part[t] >= 0 && alone.has(partPixel(F, s, t))) shows.add(s.part[t]);
    for (const n of [...shows].sort((a, b) => a - b)) out.push({k, place: s.parts[n].place, no: s.parts[n].no, own: [...alone].filter(([q]) => Math.floor(q / 65536) === s.nth[n]).map(([q, {n: sec}]) => [q % 65536, sec])});
  }
  return out;
}

// The section file (format.md names its bytes). Labels are in the order of the unpacked cell's nibbles.
export function compile(F) {
  const colours = F.sections.flatMap((s, i) => [...Array(16).keys()].filter(q => s.mask >> q & 1).map(q => [i + 1, F.line * 16 + q]));
  const room = 256 - 16 * new Set(colours.map(([, parent]) => parent >> 4)).size; // a pixel of a drawn cell is one byte: the slots of the lines the sections are on, then their colours
  if (colours.length > room) throw Error(colours.length + ' section colours: there is room for ' + room);
  const all = new Map(), cellOf = no => {
    if (!all.has(no)) {
      const {w, h, raw, order} = F.D.cell(no), out = new Uint8Array(w * h), c = F.cells.get(no);
      if (c) for (let i = 0; i < out.length; i++) out[order[i]] = Math.max(0, c.sec[i] >= 0 ? c.sec[i] : proposed(c, i));
      all.set(no, {no, w, h, raw, order, out});
    }
    return all.get(no);
  };
  for (const no of F.cells.keys()) cellOf(no);
  // a part whose labels come out as the cell's needs no exception
  const apart = exceptions(F).map(({k, place, no, own}) => {
    const c = cellOf(no), out = c.out.slice();
    for (const [i, n] of own) out[c.order[i]] = n;
    return {k, place, no, out};
  }).filter(q => q.out.some((v, i) => v !== cellOf(q.no).out[i]));
  const needed = new Set(apart.map(q => q.no));
  const cells = [...all.values()].sort((a, b) => a.no - b.no).filter(c => needed.has(c.no) || c.out.some(v => v));
  const head = Buffer.alloc(8 + 16 * F.sections.length + 2 * colours.length + 4 + 12 * cells.length + 4 + 8 * apart.length);
  head.write('SEC1', 0, 'latin1');
  head[4] = parseInt(F.conf.id, 16); head[5] = F.sections.length; head[6] = colours.length;
  let p = 8;
  for (const s of F.sections) {
    if (!/^[\x21-\x7e]{1,15}$/.test(s.name)) throw Error('A section name is 1 to 15 ASCII characters without spaces: ' + s.name);
    head.write(s.name, p, 'latin1'); p += 16;
  }
  for (const [n, parent] of colours) { head[p++] = n; head[p++] = parent; }
  head.writeUInt32LE(cells.length, p); p += 4;
  const runs = [], known = new Map();
  let end = head.length;
  const labelsAt = out => { // where the runs of these labels are, equal ones stored once
    const list = [];
    for (let i = 0; i < out.length;) {
      let n = 1;
      while (n < 255 && i + n < out.length && out[i + n] === out[i]) n++;
      list.push(out[i], n); i += n;
    }
    const bytes = Buffer.from(list), key = bytes.toString('latin1');
    if (!known.has(key)) { known.set(key, end); runs.push(bytes); end += bytes.length; }
    return known.get(key);
  };
  for (const c of cells) {
    let hash = 0x811c9dc5;
    for (const v of c.raw) hash = Math.imul(hash ^ v, 0x01000193) >>> 0;
    head.writeUInt16LE(c.no, p); head[p + 2] = c.w / 8; head[p + 3] = c.h / 8;
    head.writeUInt32LE(hash, p + 4); head.writeUInt32LE(labelsAt(c.out), p + 8);
    p += 12;
  }
  head.writeUInt32LE(apart.length, p); p += 4;
  for (const q of apart) {
    head.writeUInt16LE(q.k, p); head.writeUInt16LE(q.place, p + 2); head.writeUInt32LE(labelsAt(q.out), p + 4);
    p += 8;
  }
  return {bytes: Buffer.concat([head, ...runs]), cells: cells.length, colours: colours.length, exceptions: apart.length};
}

// The body cells' pixels that a section could show and no sprite does, by cell
function hiddenPixels(F) {
  const seen = new Map();
  for (const k of F.picture.keys()) {
    const s = spriteOf(F, k);
    for (const p of s.parts) if (lineOf(p) === F.line && !seen.has(p.no)) seen.set(p.no, new Uint8Array(F.D.cell(p.no).px.length));
    for (let t = 0; t < s.at.length; t++) if (s.part[t] >= 0) seen.get(s.parts[s.part[t]].no)[s.at[t]] = 1;
  }
  const out = [];
  for (const [no, see] of [...seen].sort((a, b) => a[0] - b[0])) {
    const c = F.D.cell(no), list = [];
    for (let i = 0; i < see.length; i++) if (!see[i] && F.any >> c.px[i] & 1) list.push(i);
    if (list.length) out.push([no, list, c]);
  }
  return {body: seen.size, out};
}

// A line for each cell that two pictures label differently, with every place where each shows its side of it.
// A picture may show the cell twice and paint one place only: the first of the two shows its section at both,
// the second only where it paints, and there the line also says where else it shows the cell. The other
// pictures that paint a side are named too: an "own" settles nothing until each of its side has one.
function conflictLines(F, only) {
  const by = new Map();
  for (const c of F.conflicts) {
    if (only && !only.has(c.k) && !only.has(c.k2)) continue;
    const key = [c.cell, c.k, c.sec, c.k2, c.sec2].join();
    if (!by.has(key)) by.set(key, {...c, at: new Set()});
    by.get(key).at.add(c.i);
  }
  // the places where a picture shows the cell's pixels in question, not by "own", and what it shows there
  const places = (c, k, want) => {
    const s = spriteOf(F, k), {lab} = labels(F, k), {alone} = F.entry.get(k), list = [];
    for (let t = 0; t < lab.length; t++) if (s.part[t] >= 0 && c.at.has(s.at[t]) && s.parts[s.part[t]].no === c.cell && want(lab[t]) && !alone.has(partPixel(F, s, t))) list.push(t);
    return list;
  };
  // the other pictures that paint one of these pixels of the cell with this section, not by "own"
  const others = (c, k, sec) => {
    const l = [...F.entry].filter(([p, e]) => {
      const s = spriteOf(F, p);
      return p !== k && s.parts.some(q => q.no === c.cell) && e.own?.some((n, t) => n === sec && s.part[t] >= 0 && c.at.has(s.at[t]) && s.parts[s.part[t]].no === c.cell && !e.alone.has(partPixel(F, s, t)));
    }).map(([p]) => p);
    return l.length ? ' (and in picture' + (l.length > 1 ? 's ' : ' ') + l.join(' ') + ')' : '';
  };
  const few = (k, l) => l.slice(0, 12).map(t => t % spriteOf(F, k).w + ',' + (t / spriteOf(F, k).w | 0)).join(' ') + (l.length > 12 ? ' ... ' + l.length + ' pixels' : '');
  // the command that keeps a side of it for its picture alone, with every pixel of that side
  const keep = (k, sec, list) => 'set ' + F.name + ' ' + +F.entry.get(k).group.split('-')[0] + ' ' + k + ' ' + F.names[sec] + ' "' + runText(list, spriteOf(F, k).w, Infinity) + '" --own';
  return [...by.values()].map(c => {
    const cellAt = spriteOf(F, c.k).at, turn = [...c.at], there = places(c, c.k, n => n === c.sec), here = places(c, c.k2, n => n === c.sec2);
    const more = others(c, c.k, c.sec), more2 = others(c, c.k2, c.sec2);
    const rest = c.k === c.k2 ? [] : places(c, c.k2, () => true).filter(t => F.entry.get(c.k2).own[t] < 0);
    return 'cell ' + c.cell + ' labelled two ways: ' + F.names[c.sec] + ' in picture ' + c.k + ' at ' + few(c.k, there.toSorted((a, b) => turn.indexOf(cellAt[a]) - turn.indexOf(cellAt[b]))) + more + '; ' + F.names[c.sec2] + ' in picture ' + c.k2 + ' at ' + few(c.k2, here) + more2 +
      (rest.length ? ' (it shows this of the cell at ' + few(c.k2, rest) + ' too, and paints nothing there, so that is ' + F.names[c.sec] + ' now: look at it as well)' : '') +
      '; only if both are right, looked at enlarged: ' + keep(c.k, c.sec, there) + ', or ' + keep(c.k2, c.sec2, here) + (more || more2 ? ' (each picture of the side you give it to needs one)' : '');
  });
}

function build(F, out, all) {
  const bad = conflictLines(F);
  if (bad.length) { console.log(bad.join('\n')); throw Error('Nothing written: ' + bad.length + ' cells are labelled two ways'); }
  const r = compile(F), hidden = hiddenPixels(F);
  save(out, r.bytes);
  let open_ = 0, guess = 0, pictures = 0;
  for (const k of F.pictures) {
    const {lab, from} = labels(F, k);
    let o = 0;
    for (let t = 0; t < lab.length; t++) { o += lab[t] === OPEN; guess += from[t] >= 3; }
    open_ += o; pictures += !o;
  }
  console.log(out + ': ' + r.bytes.length + ' bytes, ' + F.sections.length + ' sections, ' + r.colours + ' colours, ' + r.cells + ' cells of ' + hidden.body + ', ' + r.exceptions + ' exceptions');
  console.log(pictures + ' of ' + F.pictures.length + ' pictures decided; ' + open_ + ' pixels still without a decision, ' + guess + ' only proposed (the file has the proposals)');
  const total = hidden.out.reduce((n, [, l]) => n + l.length, 0);
  console.log(total + ' pixels of ' + hidden.out.length + ' cells are under other cells in every sprite and stay without a section' + (all ? ':' : ' (--hidden lists them)'));
  if (all) for (const [no, list, c] of hidden.out) console.log('  cell ' + no + ' (' + c.w + 'x' + c.h + '): ' + runText(list.map(i => (c.h - 1 - (i / c.w | 0)) * c.w + i % c.w).sort((a, b) => a - b), c.w));
}

// ---- check

// Pixels as text: 'x,y' and 'x0-x1,y', row by row
export function runText(list, w, most = 40) {
  const out = [];
  for (let i = 0; i < list.length;) {
    let n = 1;
    while (i + n < list.length && list[i + n] === list[i] + n && (list[i + n] % w)) n++;
    const x = list[i] % w, y = list[i] / w | 0;
    out.push(n > 1 ? x + '-' + (x + n - 1) + ',' + y : x + ',' + y);
    i += n;
  }
  return out.slice(0, most).join(' ') + (out.length > most ? ' ... ' + (out.length - most) + ' more runs' : '');
}

// A line for each section that an "own" of the picture gives to pixels whose cell has it there anyway. Not where
// it is of use all the same: over another label of this picture, or on a pixel of a cell labelled two ways.
function needless(F, k) {
  const s = spriteOf(F, k), {own, alone, under} = F.entry.get(k), by = new Map();
  if (alone.size) for (let t = 0; t < own.length; t++) {
    if (s.part[t] < 0 || !alone.has(partPixel(F, s, t))) continue;
    const no = s.parts[s.part[t]].no, i = s.at[t];
    if (F.cells.get(no)?.sec[i] !== own[t] || under[t] >= 0 && under[t] !== own[t] || F.conflicts.some(c => c.cell === no && c.i === i)) continue;
    by.set(own[t], (by.get(own[t]) ?? []).concat(t));
  }
  return [...by].map(([n, list]) => 'the own ' + F.names[n] + ' at ' + runText(list, s.w) + ' is not needed: the cell has it there anyway');
}

const SPECK = 12, FAR = 5;
// Specks: up to SPECK pixels of a section, cut off from the rest of it, that touch other sections which
// could show them too, in at least half as many places as the speck has pixels. Ink and empty places
// round it say nothing either way. Where blending sections meet (the bands of the hair, with no ink
// between them) small ends are usual: there a speck is one that another section mostly surrounds, or
// that is more than FAR pixels from any other of its own. A small section (the gold pieces) is
// a speck by nature and lies on skin of the same slots, so that beside what has no section it is no stray.
export function strays(F, k) {
  const s = spriteOf(F, k), {lab} = labels(F, k), seen = new Uint8Array(lab.length), out = [];
  const fine = new Map(); // pixel -> the section that is right there
  for (const [name, text] of F.entry.get(k)?.entry.lone ?? []) for (const [a, b, c, d] of boxes(text, 'lone')) for (let y = c; y <= d; y++) for (let x = a; x <= b && x < s.w; x++) fine.set(y * s.w + x, numbers(F, name, 'lone'));
  const can = (n, slot) => n === NONE || F.sections[n - 1].mask >> slot & 1;
  const blends = n => n !== NONE && F.sections[n - 1].blends;
  const alone = (list, n) => !list.some(q => {
    for (let b = -FAR; b <= FAR; b++) for (let a = -FAR; a <= FAR; a++) {
      const x = q % s.w + a, y = (q / s.w | 0) + b;
      if (x >= 0 && y >= 0 && x < s.w && y < s.h && lab[y * s.w + x] === n && !list.includes(y * s.w + x)) return true;
    }
    return false;
  });
  for (let t = 0; t < lab.length; t++) {
    if (seen[t] || lab[t] < 0 || !(F.any >> (s.px[t] & 15) & 1)) continue;
    const n = lab[t], list = spreadFrom(s, t, q => lab[q] === n && F.any >> (s.px[q] & 15) & 1, true, seen);
    if (list.length > SPECK) continue;
    const small = n !== NONE && F.sections[n - 1].small;
    const other = {};
    let around = 0, hard = 0, soft = 0;
    for (const q of list) for (let b = -1; b < 2; b++) for (let a = -1; a < 2; a++) {
      const x = q % s.w + a, y = (q / s.w | 0) + b, u = y * s.w + x;
      if (x < 0 || y < 0 || x >= s.w || y >= s.h || list.includes(u)) continue;
      around++;
      if (small && lab[u] === NONE) continue;
      if (lab[u] >= 0 && F.any >> (s.px[u] & 15) & 1 && lab[u] !== n && can(lab[u], s.px[q] & 15)) {
        other[lab[u]] = (other[lab[u]] ?? 0) + 1;
        if (blends(n) && blends(lab[u])) soft++; else hard++;
      }
    }
    const [most, count] = Object.entries(other).sort((a, b) => b[1] - a[1])[0] ?? [0, 0];
    if ((hard * 2 >= list.length && hard || count * 2 >= around || soft && !hard && alone(list, n)) && list.some(q => fine.get(q) !== n)) out.push([n, list.sort((a, b) => a - b), +most]);
  }
  return out;
}

// How unlike two slots are: 0 the same, up to 1 (ink, nothing or another kind of colour against it)
const UNLIKE = new Float32Array(256);
for (let a = 0; a < 16; a++) for (let b = 0; b < 16; b++) {
  const kind = v => v < 2 ? v : v < 9 ? 2 : v < 10 ? 3 : 4;
  UNLIKE[a << 4 | b] = kind(a) !== kind(b) ? 1 : Math.min(.6, .15 * Math.abs(a - b));
}
// the places looked at round a pixel: its 5 by 5, then two rings
const ROUND = [];
for (let b = -2; b < 3; b++) for (let a = -2; a < 3; a++) ROUND.push([a, b]);
for (const r of [4, 7]) for (let b = -1; b < 2; b++) for (let a = -1; a < 2; a++) if (a || b) ROUND.push([a * r, b * r]);
ROUND.sort((p, q) => Math.hypot(...p) - Math.hypot(...q));

// A picture's slots with nothing for 8 pixels round it, so a place near the edge can be read
function framed(F, k) {
  const s = spriteOf(F, k), P = 8, W = s.w + 2 * P, b = new Uint8Array(W * (s.h + 2 * P));
  if (s.framed) return s.framed;
  for (let y = 0; y < s.h; y++) for (let x = 0; x < s.w; x++) if (s.part[y * s.w + x] >= 0) b[(y + P) * W + x + P] = s.px[y * s.w + x] & 15;
  return s.framed = {b, W, P, off: ROUND.map(([x, y]) => y * W + x)};
}
// How far the drawing of B lies from the same drawing in A: B's pixel x,y is at x + dx, y + dy
function shiftOf(F, a, b, reach = 24) {
  const A = spriteOf(F, a), B = spriteOf(F, b), list = [];
  for (let y = 0; y < B.h; y += 2) for (let x = y >> 1 & 1; x < B.w; x += 2) if (B.part[y * B.w + x] >= 0) list.push([x, y, B.px[y * B.w + x] & 15]);
  let best = {score: -1};
  for (let v = -reach; v <= reach; v++) for (let u = -reach; u <= reach; u++) {
    const dx = A.ox - B.ox + u, dy = A.oy - B.oy + v;
    let n = 0;
    for (const [x, y, c] of list) {
      const X = x + dx, Y = y + dy;
      if (X >= 0 && Y >= 0 && X < A.w && Y < A.h && A.part[Y * A.w + X] >= 0 && (A.px[Y * A.w + X] & 15) === c) n++;
    }
    const score = n / list.length - .002 * Math.hypot(u, v);
    if (score > best.score) best = {score, dx, dy};
  }
  return best;
}
// The unlikeness of the surroundings of A's pixel q and B's pixel p (places in framed), stopping past `most`
function unlike(A, q, B, p, most) {
  let c = 0;
  for (let i = 0; i < ROUND.length && c < most; i++) c += UNLIKE[A.b[q + A.off[i]] << 4 | B.b[p + B.off[i]]];
  return c;
}

const LIKE = 8; // the most the surroundings of two pixels may differ and still be the same drawing (UNLIKE, summed over ROUND)

// The pixels of b, shown after a, whose section is not the one of the same drawing in a: where b is
// drawn as a is around some pixel up to 7 away, that pixel and its neighbours name the sections it may have
function jumps(F, a, b) {
  const A = spriteOf(F, a), B = spriteOf(F, b), la = labels(F, a).lab, lb = labels(F, b).lab;
  const fa = framed(F, a), fb = framed(F, b), {score, dx, dy} = shiftOf(F, a, b), R = 7, marks = new Int8Array(lb.length).fill(OPEN);
  const near = (x, y, n) => {
    for (let v = -1; v < 2; v++) for (let u = -1; u < 2; u++) if (x + u >= 0 && y + v >= 0 && x + u < A.w && y + v < A.h && la[(y + v) * A.w + x + u] === n) return true;
    return false;
  };
  for (let t = 0; t < lb.length; t++) {
    const x = t % B.w, y = t / B.w | 0, slot = B.px[t] & 15;
    if (lb[t] < 0 || !(F.any >> slot & 1) || near(x + dx, y + dy, lb[t])) continue;
    let best = LIKE, at = -1;
    const p = (y + fb.P) * fb.W + x + fb.P;
    for (let v = -R; v <= R; v++) for (let u = -R; u <= R; u++) {
      const X = x + dx + u, Y = y + dy + v;
      if (X < 0 || Y < 0 || X >= A.w || Y >= A.h || la[Y * A.w + X] < 0 || !(F.any >> (A.px[Y * A.w + X] & 15) & 1)) continue;
      const far = .05 * Math.hypot(u, v), c = far + unlike(fa, (Y + fa.P) * fa.W + X + fa.P, fb, p, best - far);
      if (c < best) { best = c; at = Y * A.w + X; }
    }
    if (at >= 0 && !near(at % A.w, at / A.w | 0, lb[t])) marks[t] = la[at];
  }
  const seen = new Uint8Array(marks.length), out = [];
  for (let t = 0; t < marks.length; t++) {
    if (marks[t] < 0 || seen[t]) continue;
    const list = spreadFrom(B, t, q => marks[q] === marks[t] && lb[q] === lb[t], true, seen);
    if (list.length > 1) out.push(list.length + ' pixels jump from ' + F.names[marks[t]] + ' to ' + F.names[lb[t]] + ' in ' + b + ' at ' + runText(list.sort((p, q) => p - q), B.w, 12));
  }
  // in two pictures much alike, a section that shrinks, grows or comes and goes
  if (score < .4) return out;
  const count = (l, s, n) => l.reduce((q, v, t) => q + (v === n && F.any >> (s.px[t] & 15) & 1), 0);
  for (let n = 1; n < F.names.length; n++) {
    const was = count(la, A, n), is = count(lb, B, n);
    if (Math.max(was, is) >= 8 && Math.min(was, is) < .6 * Math.max(was, is)) out.push(F.names[n] + ' goes from ' + was + ' pixels to ' + is);
  }
  return out;
}

// The pairs of sprites shown one after the other in the animations, each once, by its pictures
function neighbours(F, mine) { // mine: only those with one of these pictures
  const ours = k => !mine || F.kindOf.get(k)?.some(q => mine.has(q));
  const out = new Map();
  for (const {frames} of Object.values(F.groups.animations)) for (let i = 1; i < frames.length; i++) {
    const [a, b] = [frames[i - 1], frames[i]];
    if (!ours(a) && !ours(b)) continue;
    const p = F.picture.get(a), q = F.picture.get(b);
    if (p === undefined || q === undefined || p === q) continue;
    const key = Math.min(p, q) + ',' + Math.max(p, q);
    if (!out.has(key)) out.set(key, [a, b]);
  }
  return [...out.values()];
}

function check(F, only) {
  const groups = only ? [only] : [...new Set([...Object.keys(F.groups.groups), ...F.sources.keys()])].sort();
  const mine = new Set(groups.flatMap(g => picturesOf(F, g)));
  const beside = neighbours(F, only && mine);
  need(F, [...mine, ...beside.flat()]);
  const looked = new Set(); // a picture that two groups list, or a file besides its group, is looked at once
  let faults = 0, done = 0;
  const say = text => { faults++; console.log('  ' + text); };
  for (const g of groups) {
    const list = picturesOf(F, g).filter(k => !looked.has(k)), blank = [];
    list.forEach(k => looked.add(k));
    console.log(g + ': ' + list.length + ' pictures');
    for (const k of list) {
      const s = spriteOf(F, k), {lab, from} = labels(F, k), e = F.entry.get(k);
      const open_ = [], guess = [], where = 'picture ' + k + ': ';
      for (let t = 0; t < lab.length; t++) if (lab[t] === OPEN) open_.push(t); else if (from[t] >= 3) guess.push(t);
      if (!e && open_.length) { blank.push(k); continue; }
      if (open_.length) say(where + open_.length + ' undecided: ' + runText(open_, s.w));
      const other = guess.filter(t => [...F.cells.get(s.parts[s.part[t]].no).guess.values()].some(q => q[s.at[t]] >= 0 && q[s.at[t]] !== lab[t]));
      if (guess.length) say(where + guess.length + ' only proposed: look at it, then confirm it' + (other.length ? ' (another group proposes something else for ' + other.length + ' of them)' : ''));
      if (e) for (const l of [...e.idle, ...needless(F, k)]) say(where + l);
      for (const [n, px, m] of strays(F, k)) say(where + 'stray ' + F.names[n] + ' in ' + F.names[m] + ': ' + runText(px, s.w));
      if (!open_.length && !guess.length) done++;
    }
    if (blank.length) { faults++; console.log('  not labelled yet: ' + blank.join(' ')); }
  }
  for (const l of misplaced(F, only)) say(l);
  for (const l of conflictLines(F, only && mine)) say(l);
  const whole = k => labels(F, k).lab.every(n => n !== OPEN);
  for (const [a, b] of beside) {
    if (!mine.has(F.picture.get(a)) && !mine.has(F.picture.get(b)) || !whole(a) || !whole(b)) continue;
    const [p, q] = [a, b].map(k => F.picture.get(k)), fine = (i, j) => (F.entry.get(i)?.entry.steady ?? '').split(/\s+/).includes(String(j));
    if (!fine(p, q) && !fine(q, p)) for (const l of jumps(F, a, b)) say('sprite ' + a + ' to ' + b + ': ' + l);
  }
  for (const g of only ? [] : [null]) {
    const at = new Map();
    for (const [n, q] of Object.entries(F.groups.groups)) for (const k of q.pictures) at.set(k, (at.get(k) ?? []).concat(n));
    for (const k of F.pictures) if (at.get(k)?.length !== 1) say('picture ' + k + ' is in ' + (at.get(k)?.join(' and ') ?? 'no group'));
  }
  console.log(done + ' of ' + mine.size + ' pictures are finished; ' + (faults ? faults + ' things to see to' : 'nothing to see to'));
  return faults;
}

// ---- seed

// Propose sections for the pixels of picture b that no picture has decided, from pictures `like`:
// each pixel takes the section of the pixel with the likest surroundings near the same place, then
// each area between ink lines settles on what most of it says, or on smooth borders where it is split.
// What the group already proposes for a cell's pixel stays, and a pixel seen twice gets one section.
function propose(F, b, like) {
  const B = spriteOf(F, b), {lab, from} = labels(F, b), fb = framed(F, b), R = 12;
  const can = (n, slot) => n === NONE || F.sections[n - 1].mask >> slot & 1;
  const todo = [], votes = new Map(), twins = new Map();
  for (let t = 0; t < lab.length; t++) if (lab[t] === OPEN || from[t] === 4) todo.push(t);
  if (!todo.length) return null;
  const sources = like.map(({k, dx, dy}) => ({dx, dy, A: spriteOf(F, k), la: labels(F, k).lab, fa: framed(F, k), moved: new Map()}));
  for (const t of todo) {
    const x = t % B.w, y = t / B.w | 0, slot = B.px[t] & 15, p = (y + fb.P) * fb.W + x + fb.P, v = {};
    for (const S of sources) {
      const {A, la, fa} = S;
      let best = 1e9, at = null;
      const look = (u, w) => {
        const X = x + S.dx + u, Y = y + S.dy + w;
        if (X < 0 || Y < 0 || X >= A.w || Y >= A.h) return;
        const n = la[Y * A.w + X];
        if (n < 0 || !can(n, slot) || UNLIKE[A.px[Y * A.w + X] & 15 | slot << 4] === 1) return;
        const far = .12 * Math.hypot(u, w);
        if (far >= best) return;
        const c = far + unlike(fa, (Y + fa.P) * fa.W + X + fa.P, fb, p, best - far);
        if (c < best) { best = c; at = [u, w, n]; }
      };
      const left = S.moved.get(t - 1), up = S.moved.get(t - B.w); // what suits the pixel beside it is a good first try
      if (left) look(left[0], left[1]);
      if (up) look(up[0], up[1]);
      look(0, 0);
      for (let w = -R; w <= R; w++) for (let u = -R; u <= R; u++) look(u, w);
      if (at) { S.moved.set(t, at); v[at[2]] = (v[at[2]] ?? 0) + 1 / (1 + best); }
    }
    // the same pixel of a cell shown twice: one count for both
    const twin = twins.get(pixelId(B, t));
    if (twin) for (const [n, c] of Object.entries(v)) twin[n] = (twin[n] ?? 0) + c; else twins.set(pixelId(B, t), v);
    votes.set(t, twin ?? v);
  }
  const top = v => Object.entries(v).sort((p, q) => q[1] - p[1])[0];
  const out = lab.slice(), seen = new Uint8Array(lab.length);
  for (const t of todo) out[t] = votes.get(t) && top(votes.get(t)) ? +top(votes.get(t))[0] : OPEN;
  for (const t0 of todo) {
    if (seen[t0]) continue;
    const area = areaOf(F, B, t0), sum = {};
    let all = 0;
    for (const t of area) {
      seen[t] = 1;
      for (const [n, c] of votes.has(t) ? Object.entries(votes.get(t)) : [[lab[t], 1]]) { sum[n] = (sum[n] ?? 0) + c; all += c; }
    }
    if (!all) continue;
    const [n, c] = top(sum), free = area.filter(t => votes.has(t));
    if (c >= .85 * all) { for (const t of free) if (can(+n, B.px[t] & 15)) out[t] = +n; continue; }
    const inside = new Set(area);
    for (let turn = 0; turn < 3; turn++) {
      const old = out.slice();
      for (const t of free) {
        const v = {};
        for (let w = -2; w < 3; w++) for (let u = -2; u < 3; u++) {
          const q = t + w * B.w + u;
          if (Math.abs(q % B.w - t % B.w) > 2 || !inside.has(q) || old[q] < 0 || !can(old[q], B.px[t] & 15)) continue;
          v[old[q]] = (v[old[q]] ?? 0) + (votes.has(q) ? 1 : 2) * (u || w ? 1 : 2);
        }
        if (top(v)) out[t] = +top(v)[0];
      }
    }
  }
  const first = new Map(); // where the areas of a pixel shown twice settled apart, the first one's section
  for (const t of todo) { const q = pixelId(B, t); if (!first.has(q)) first.set(q, out[t]); else out[t] = first.get(q); }
  return {out, todo: new Set(todo)};
}

function seed(F, group, pictures) {
  if (!F.sources.has(group)) F.sources.set(group, {pictures: {}});
  const data = F.sources.get(group), all = picturesOf(F, group);
  for (const k of pictures ?? all) mayWrite(F, group, k);
  const open_ = k => labels(F, k).lab.reduce((n, l) => n + (l === OPEN), 0);
  let left = (pictures ?? all).filter(k => !F.entry.get(k)?.entry.confirmed);
  for (const k of left) if (F.entry.has(k)) delete F.entry.get(k).entry.proposed;
  paintCells(F);
  // the pictures shown just before or after each, from the animations
  const beside = new Map();
  for (const [a, b] of neighbours(F)) for (const [p, q] of [[a, b], [b, a]].map(l => l.map(k => F.picture.get(k)))) beside.set(p, (beside.get(p) ?? new Set()).add(q));
  const likeness = new Map();
  const shift = (a, b) => { const key = a + ',' + b; if (!likeness.has(key)) likeness.set(key, {k: a, ...shiftOf(F, a, b)}); return likeness.get(key); };
  const ready = new Set(F.pictures.filter(k => !left.includes(k) && !open_(k)));
  while (left.length) {
    // the next one is the picture most like one that has its sections
    let next = null;
    for (const b of left) {
      const near = [...ready].map(a => [beside.get(b)?.has(a) ? 0 : all.includes(a) ? 1 : 2, Math.abs(a - b), a]).sort((p, q) => p[0] - q[0] || p[1] - q[1]).slice(0, 8);
      const like = near.map(([, , a]) => shift(a, b)).sort((p, q) => q.score - p.score).slice(0, 2);
      if (!next || (like[0]?.score ?? 0) > (next.like[0]?.score ?? 0)) next = {b, like};
    }
    const {b, like} = next, {from, lab} = labels(F, b);
    left = left.filter(k => k !== b);
    const own = from.reduce((n, f) => n + (f === 1), 0), carried = from.reduce((n, f) => n + (f === 2), 0), here = from.reduce((n, f) => n + (f === 3), 0);
    const entry = data.pictures[b] ??= {};
    const fresh = from.some((f, t) => f === 4 || lab[t] === OPEN); // something the group says nothing of
    if (fresh && like.length) {
      const r = propose(F, b, like.filter(l => l.score > .6 * like[0].score));
      entry.proposed = toRows(F, spriteOf(F, b), r.out, t => r.todo.has(t));
    }
    if (!F.entry.has(b)) F.entry.set(b, {group, entry});
    paintCells(F);
    ready.add(b);
    const now = labels(F, b);
    console.log('picture ' + b + ': ' + own + ' pixels labelled here, ' + carried + ' carried from cells already labelled, ' + here + ' proposed in a picture before, ' + (now.from.reduce((n, f) => n + (f === 3), 0) - here) + ' proposed now' + (like.length && fresh ? ' from picture ' + like.map(l => l.k + ' (' + Math.round(100 * l.score) + '% alike)').join(' and ') : '') + ', ' + open_(b) + ' left');
  }
  saveGroup(F, group);
}

// ---- groups

// The animations of data/char_XX.c: {name: {frames}}, the sprites each shows one after the
// other, by the arrays' names, in the order of the tables. An array whose last frame has no END_OF_DATA
// runs on into the next one; the frame after the last (CG_NEXT) ends the list, so that the step back to
// it is seen too.
function animations(F) {
  const text = readFileSync(fileURLToPath(new URL('../../data/char_' + F.conf.id.toLowerCase() + '.c', import.meta.url)), 'utf8');
  const list = [], tables = new Map();
  for (const [, , name, body] of text.matchAll(/(const Sint32 (?:\*const )?)(pl\w+)\[\] = \{([\s\S]*?)\n\};/g)) {
    if (/_tbl$/.test(name)) { tables.set(name, body.match(/pl\w+/g) ?? []); continue; }
    const frames = [...body.matchAll(/(?:CG|EF)_FRAME\(([^)]*)\)/g)].map(m => m[1].split(',').map(v => v.trim()));
    list.push({name, spr: frames.map(f => +f[4]), end: frames.at(-1)?.[3] === 'END_OF_DATA', next: body.match(/CG_NEXT\( (\w+) \)/)?.[1]});
  }
  const place = new Map(list.map((a, i) => [a.name, i])), out = {};
  const order = [...new Set([...tables.values()].flat().concat(list.map(a => a.name)))];
  const short = n => n.replace(/^pl[0-9a-f]+_/, '');
  for (const name of order) {
    if (/_loop$/.test(name) || !place.has(name)) continue;
    let i = place.get(name);
    const spr = [...list[i].spr];
    while (!list[i].end && i + 1 < list.length && list[i].spr.length) spr.push(...list[++i].spr);
    if (list[i].next) spr.push(list[place.get(list[i].next)].spr[0]);
    out[short(name)] = {frames: spr.filter(k => k >= 0).map(k => k & 0x7fff).filter((k, j, l) => j === 0 || k !== l[j - 1])};
  }
  return out;
}

function makeGroups(F) {
  const names = F.conf.animations ?? {}, all = animations(F), groups = {}, taken = new Set(), kept = {};
  const add = (title, animation, list) => {
    const n = Math.ceil(list.length / 12);
    for (let i = 0; i < n; i++) {
      const part = list.slice(Math.round(i * list.length / n), Math.round((i + 1) * list.length / n));
      const slug = title.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '') + (n > 1 ? '-' + (i + 1) : '');
      groups[String(part[0]).padStart(4, '0') + '-' + slug] = {name: title + (n > 1 ? ', part ' + (i + 1) + ' of ' + n : ''), animation, pictures: part};
    }
  };
  for (const [key, a] of Object.entries(all)) {
    if (!a.frames.some(k => F.picture.has(k))) continue;
    const title = names[key] ?? key.replace(/_/g, ' ');
    kept[key] = {name: title, frames: a.frames};
    const list = [...new Set(a.frames.filter(k => F.picture.has(k)).map(k => F.picture.get(k)))].filter(k => !taken.has(k));
    list.forEach(k => taken.add(k));
    add(title, key, list);
  }
  let run = [];
  const rest = F.pictures.filter(k => !taken.has(k));
  rest.forEach((k, i) => { run.push(k); if (rest[i + 1] - k > 3 || i === rest.length - 1) { add('no animation', null, run); run = []; } });
  F.groups = {groups: Object.fromEntries(Object.entries(groups).sort()), animations: kept};
  const line = o => JSON.stringify(o).replaceAll('":', '": ').replaceAll(',', ', ').replaceAll(',  ', ', ');
  const block = o => '{\n' + Object.entries(o).map(([k, v]) => '    ' + JSON.stringify(k) + ': ' + line(v)).join(',\n') + '\n  }';
  save(F.dir + 'groups.json', '{\n  "groups": ' + block(F.groups.groups) + ',\n  "animations": ' + block(kept) + '\n}\n');
  for (const [g, q] of Object.entries(F.groups.groups)) console.log(g + ' (' + q.animation + '): ' + q.pictures.join(' '));
  console.log(F.picture.size + ' sprites, ' + F.pictures.length + ' pictures, ' + Object.keys(groups).length + ' groups');
  mapGroups(F);
  for (const l of misplaced(F)) console.log(l);
}

// ---- The command line

// The options by name, and the other words in order. `valued` are the tool's own options that take the word
// after them, `flags` those that stand alone. Anything else with a dash in front stops the tool: were it let
// through, a misspelled --dir would work on the real sources.
export function options(args, valued, flags) {
  const o = {}, rest = [];
  for (let i = 0; i < args.length; i++) {
    const a = args[i];
    if (flags.includes(a)) o[a.slice(2)] = true;
    else if (['--disc', '--dir', ...valued].includes(a)) {
      const v = args[++i];
      if (!v || v.startsWith('-')) throw Error(a + ' needs a value after it');
      o[a.slice(2)] = v;
    } else if (a.startsWith('-') && a !== '-') throw Error('No option ' + a);
    else rest.push(a);
  }
  return [o, rest];
}
// Several commands on one line, with a + between them
export function several(args) {
  const out = [[]];
  for (const a of args) if (a === '+') out.push([]); else out.at(-1).push(a);
  return out;
}
// Words after the last one a command takes stop it: pixels without their quotes, or pictures without commas
export function noMore(words, most) {
  if (words.length > most) throw Error('Too much on the line: ' + words.slice(most).join(' ') + ' (pixels go in quotes, "40,25 26-33,27", and pictures have commas between them, 92,94)');
}

function main(args) {
  const [o, [verb, name, ...rest]] = options(args, [], ['--hidden', '--own']), most = {build: 1, check: 1, seed: 2, set: 4, confirm: 2, groups: 0};
  if (!name || !Object.hasOwn(most, verb)) throw Error('node sections.mjs build|check|seed|set|confirm|groups NAME ... (see format.md)');
  noMore(rest, most[verb]);
  if (o.own && verb !== 'set') throw Error('--own goes with set');
  const F = load(name, o, verb === 'check' && !!rest[0]), list = t => t.split(',').map(Number);
  if (verb === 'build') return build(F, rest[0] ?? (o.dir ? F.dir : HERE) + F.conf.file, o.hidden);
  if (verb === 'groups') return makeGroups(F);
  if (verb === 'check') { if (check(F, rest[0] && groupOf(F, rest[0]))) process.exitCode = 1; return; }
  if (!rest[0]) throw Error('Name the group');
  const group = groupOf(F, rest[0]);
  if (verb === 'seed') return seed(F, group, rest[1] && list(rest[1]));
  if (!rest[1]) throw Error('Name the picture');
  if (verb === 'set') {
    const [, , section, text] = rest, k = +rest[1];
    if (!text) throw Error('node sections.mjs set NAME GROUP PICTURE SECTION "x,y x0-x1,y" [--own]');
    numbers(F, section, 'set'); boxes(text, 'set');
    mayWrite(F, group, k);
    if (!F.sources.has(group)) F.sources.set(group, {pictures: {}});
    const e = F.sources.get(group).pictures[k] ??= {}, fix = e[o.own ? 'own' : 'fix'] ??= [];
    if (fix.at(-1)?.[0] === section) fix.at(-1)[1] += ' ' + text; else fix.push([section, text]);
    if (!F.entry.has(k)) F.entry.set(k, {group, entry: e});
    paintCells(F);
    refuseSet(F);
    saveGroup(F, group);
    for (const l of [...F.entry.get(k).idle, ...needless(F, k)]) console.log('picture ' + k + ': ' + l);
    return;
  }
  confirm(F, group, list(rest[1]));
}

// The pictures stand as `view` shows them. The proposals seen in one become its own, whichever picture
// of the group they were written in; what lay unseen under another picture's labels goes.
function confirm(F, group, pictures) {
  if (!F.sources.has(group)) F.sources.set(group, {pictures: {}});
  const data = F.sources.get(group);
  for (const k of pictures) {
    mayWrite(F, group, k);
    const {lab, from} = labels(F, k), n = lab.reduce((q, l) => q + (l === OPEN), 0);
    if (n) throw Error('Picture ' + k + ' still has ' + n + ' undecided pixels');
    const agreed = F.entry.get(k)?.agreed, rows = toRows(F, spriteOf(F, k), lab, t => from[t] >= 3 || agreed?.[t]);
    const {proposed, ...rest} = data.pictures[k] ?? {}, entry = {...rest, confirmed: true, ...(Object.keys(rows).length ? {proposed: rows} : {})};
    data.pictures[k] = {confirmed: true, ...entry};
    F.entry.set(k, {group, entry: data.pictures[k]});
    paintCells(F);
  }
  const bad = conflictLines(F, new Set(pictures));
  if (bad.length) { console.log(bad.join('\n')); throw Error('Nothing confirmed: put right first what is labelled two ways'); }
  saveGroup(F, group);
  console.log(group + ': confirmed ' + pictures.join(','));
}

if (process.argv[1] && fileURLToPath(import.meta.url) === fileURLToPath(new URL('file:///' + process.argv[1].replaceAll('\\', '/')))) {
  for (const args of several(process.argv.slice(2))) try { main(args); } catch (e) { console.error(e.message); process.exitCode = 1; }
}
