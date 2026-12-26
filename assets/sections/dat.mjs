// A character file's sprites as pixels (format.md), and the PNG writer.
//   open(id, disc)     the cells, the sprites' parts and the colours of the PLxx_DAT.BIN in the folder disc
//   sprite(D, k, line) a sprite put together, its parts of one palette line apart from the rest
//   png(path, w, h, rgb)
import {readFileSync, writeFileSync, existsSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {deflateSync, crc32} from 'node:zlib';

// The disc folder of the main checkout's build: a worktree has no disc of its own until it is installed.
// A worktree's .git is a file that names its folder inside the main checkout's .git.
export function discFolder() {
  let root = fileURLToPath(new URL('../../', import.meta.url)).replaceAll('\\', '/');
  if (existsSync(root + '.git')) {
    try { root = readFileSync(root + '.git', 'utf8').match(/gitdir: (.*)\/\.git\/worktrees\//)[1] + '/'; } catch { }
  }
  return root + 'ports/build-dist/disc/';
}

// The game's LZ: a flag byte, then for each of its bits, the top one first, a byte to copy or a
// byte that says how far back (its high nibble) to copy how many (the low one) from
function unpack(b, p, size) {
  const o = new Uint8Array(size);
  let d = 0, flag = 0, bit = 0;
  while (d < size && p < b.length) {
    if (!bit) { flag = b[p++]; bit = 128; }
    if (flag & bit) {
      const c = b[p++];
      let n = (c & 15) + 2, s = d - (c >> 4) - 1;
      while (n-- && d < size) { o[d++] = s >= 0 ? o[s] : 0; s++; }
    } else o[d++] = b[p++];
    bit >>= 1;
  }
  return o;
}

const spread = v => { let i = 0; for (let k = 0; v >> k; k++) i |= (v >> k & 1) << 2 * k; return i; };

// Where a cell's pixel is among its unpacked nibbles (the low one of a byte first): squares as wide
// as the cell's short side, each twiddled. The only place that knows the order.
export function nibble(w, h, x, y) {
  const m = Math.min(w, h);
  return (w > h ? (x / m | 0) : (y / m | 0)) * m * m + (spread(x % m) << 1) + spread(y % m);
}

export function open(id, disc) {
  const path = (disc ?? discFolder()).replace(/[\\/]*$/, '/') + 'PL' + id.toUpperCase() + '_DAT.BIN';
  const b = readFileSync(path), cache = new Map(), orders = new Map(), lists = new Map();
  const CELLS = b.readUInt32LE(0), SPRITES = b.readUInt32LE(4), COLOURS = b.readUInt32LE(8);
  // nibble()'s places for a size, row by row
  const order = (w, h) => {
    const key = w + ',' + h;
    if (!orders.has(key)) {
      const o = new Uint32Array(w * h);
      for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) o[y * w + x] = nibble(w, h, x, y);
      orders.set(key, o);
    }
    return orders.get(key);
  };
  // {w, h, raw, px, order}: the unpacked bytes, and the slots row by row, the bottom row first
  const cell = no => {
    if (cache.has(no)) return cache.get(no);
    const q = CELLS + b.readUInt32LE(CELLS + 4 * no), w = b[q + 2] * 8, h = b[q + 3] * 8;
    const raw = unpack(b, q + 4, w * h / 2), at = order(w, h), px = new Uint8Array(w * h);
    for (let i = 0; i < px.length; i++) px[i] = at[i] & 1 ? raw[at[i] >> 1] >> 4 : raw[at[i] >> 1] & 15;
    const c = {w, h, raw, px, order: at};
    cache.set(no, c);
    return c;
  };
  // a sprite's cells, the front one first: {x, y, w, h, attr, no, place}, w and h the part of the cell
  // drawn, place where it is in the file's list (an empty one is left out here)
  const parts = k => {
    if (!lists.has(k)) lists.set(k, readParts(k));
    return lists.get(k);
  };
  const readParts = k => {
    const p = SPRITES + b.readUInt32LE(SPRITES + 4 * k), n = b.readUInt16LE(p), out = [];
    let x = 0, y = 0;
    if (n > 512) return out;
    for (let i = 0; i < n; i++) {
      const q = p + 2 + 8 * i, no = b.readUInt16LE(q + 6), e = CELLS + b.readUInt32LE(CELLS + 4 * no);
      x -= b.readInt16LE(q); y -= b.readInt16LE(q + 2);
      if (b[e] && b[e + 1]) out.push({x, y, w: b[e] * 8, h: b[e + 1] * 8, attr: b.readUInt16LE(q + 4), no, place: i});
    }
    return out;
  };
  const color = (set, line, slot) => {
    const c = b.readUInt16LE(COLOURS + 256 * set + 32 * line + 2 * slot);
    return [8, 4, 0].map(k => (c >> k & 15) * 17);
  };
  return {id, sprites: b.readUInt32LE(SPRITES) / 4, cell, parts, color};
}

export const lineOf = part => (part.attr & 0x3ff) >> 4;

// A sprite put together. px: palette line * 16 + slot, 0 for nothing. For the pixels of `line`, part
// says which of the parts shows there and at which of its cell's pixels (-1 everywhere else).
// Where cells overlap, the first in the list is in front.
export function sprite(D, k, line = 0) {
  const parts = D.parts(k);
  if (!parts.length) return null;
  const x0 = Math.min(...parts.map(p => p.x)), y0 = Math.min(...parts.map(p => p.y));
  const w = Math.max(...parts.map(p => p.x + p.w)) - x0, h = Math.max(...parts.map(p => p.y + p.h)) - y0;
  const px = new Uint16Array(w * h), part = new Int16Array(w * h).fill(-1), at = new Int32Array(w * h).fill(-1);
  parts.forEach((p, n) => {
    const c = D.cell(p.no), mine = lineOf(p) === line;
    for (let y = 0; y < p.h; y++) for (let x = 0; x < p.w; x++) {
      const sx = p.attr & 0x8000 ? p.w - 1 - x : x, sy = c.h - 1 - (p.attr & 0x4000 ? p.h - 1 - y : y);
      if (sx >= c.w || sy < 0 || sy >= c.h) continue;
      const v = c.px[sy * c.w + sx], t = (p.y - y0 + y) * w + p.x - x0 + x;
      if (!v || px[t]) continue;
      px[t] = lineOf(p) << 4 | v;
      if (mine) { part[t] = n; at[t] = sy * c.w + sx; }
    }
  });
  return {k, w, h, ox: -x0, oy: -y0, px, parts, part, at};
}

export function png(path, w, h, rgb) {
  const raw = Buffer.alloc(h * (1 + 3 * w));
  for (let y = 0; y < h; y++) Buffer.from(rgb.buffer, rgb.byteOffset + 3 * w * y, 3 * w).copy(raw, y * (1 + 3 * w) + 1);
  const chunk = (type, d) => {
    const o = Buffer.alloc(12 + d.length);
    o.writeUInt32BE(d.length); o.write(type, 4, 'latin1'); d.copy(o, 8);
    o.writeUInt32BE(crc32(o.subarray(4, 8 + d.length)) >>> 0, 8 + d.length);
    return o;
  };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(w); head.writeUInt32BE(h, 4); head[8] = 8; head[9] = 2;
  writeFileSync(path, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', head), chunk('IDAT', deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
