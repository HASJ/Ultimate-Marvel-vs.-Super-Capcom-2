// Draws the fighters' pictures in the shapes the game shows them in, to check a frame by eye.
//
//   node sheet.mjs hyper|tag|team|life OUT.png [NAME ...] [--cols N] [--zoom Z] [--colour C] [--art shout|calm] [--disc FOLDER]
//
// hyper, tag and team show the shouting drawing (../shout, shout.json; team is the versus screen's too), or as in the
// game the painting (maps/v2, frames.json) of a fighter whose drawing has no map there; --art gives one of the two. life
// shows the painting's face (life.json) as a square over the three assist types' colours.
// NAME is a fighter of maps/v2/roster.json (none: all of them, 8 a row, over as many files as it takes: OUT_1.png,
// OUT_2.png, ...). C is the fighter's colour, 0 to 5. The disc folder gives the colours (PLxx_DAT.BIN). Needs
// ImageMagick's `magick`. hud.png is the game's life bars and gauge, cut from a shot, laid over the hyper picture.
// Everything is drawn as player 2 sees it: not mirrored, the screen's side at the right.
import {existsSync, readFileSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {dirname, join, resolve} from 'node:path';

const HERE = dirname(fileURLToPath(import.meta.url)), MAPS = join(HERE, '../maps/v2'), SHOUT = join(HERE, '../shout');
const rgb = v => [(v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17];
// the numbers of a map that no palette changes
const FIXED = Object.entries(JSON.parse(readFileSync(join(HERE, '../maps/fixed.json')))).map(([i, v]) => [+i, rgb(parseInt(v, 16))]);

/* The shapes. A picture covers u 0 to 1 from its left and v 0 to 1 from its top; a frame's [x, y, w] is the
   drawing's pixel at (0, 0) and the drawing's width over u 0 to 1. `at` takes a screen dot and gives [u, v], or
   nothing outside the shape. The numbers come from the vertices of DM00POL.BIN's objects.

   hyper and tag, object 108 (150 by 304 units): an arrow, its tip at x 71.05 and u 0, its flat edge at x -78.155 and
   u 1; u 0.5 is at x 0, so u runs a little faster on the tip's side. At rest it is 336 by 681 dots, its top at line
   -55 and its tip 303 dots from the screen's side; for a tag 0.11 of the size at depth -60.
   team, objects 109 to 111 (one for each of a side's three fighters): a hexagon 33.264 units wide, its points at the
   left and right, and 28.808 high; u -0.003 to 0.996 and v 0.014 to 0.998 show, so the whole texture is 0.879 as
   high as it is wide. At rest, at depth -60, 5.333 dots a unit: 177 by 154 dots, inside a
   light blue border (not drawn here); the life bars cover the top 16 dots of the upper of the three.
   life: a square, of which the bars' frames show the middle 96%; a fourth value, true, turns it round. */
export const RATIO = {hyper: 681 / 336, tag: 681 / 336, team: (28.808 / 0.984) / (33.264 / 0.999), life: 1};
const arrow = (x, y, unitX, unitY) => { // x from the tip, y from the middle, in dots
  const d = x / unitX, e = y / unitY;
  if (Math.abs(e) > 152.25 || d > 149.205 || d < 71.05 * Math.abs(e) / 152.25) return;
  return [d < 71.05 ? d / 142.1 : 0.5 + (d - 71.05) / 156.31, 0.5 + e / 304.5];
};
export const SHAPE = {
  hyper: {w: 315, h: 480, hud: true, at: (x, y) => arrow(x - 12, y - 285, 336 / 149.205, 681 / 304.5)},
  tag: {w: 96, h: 187, at: (x, y) => arrow(x - 4, y - 93.5, 0.5867, 0.5867)},
  team: {w: 177, h: 154, at: (x, y) => {
    const a = (x - 88.5) / 5.333, b = (y - 77) / 5.333;
    if (Math.abs(b) > 14.404 || Math.abs(a) > 16.632 - Math.abs(b) * 0.5774) return;
    return [-0.003 + (a + 16.632) / 33.264 * 0.999, 0.014 + (b + 14.404) / 28.808 * 0.984];
  }},
  life: {w: 36, h: 36, at: (x, y) => [0.018 + 0.964 * x / 36, 0.018 + 0.964 * y / 36]},
};

/* a colour of a fighter: 128 entries of 4 bits a channel, 16 to a line */
function palette(disc, id, colour) {
  const b = readFileSync(join(disc, `PL${id}_DAT.BIN`)), at = b.readUInt32LE(8) + 256 * colour;
  return Array.from({length: 128}, (_, i) => {
    return rgb(b.readUInt16LE(at + 2 * i));
  });
}

export const hasShout = name => existsSync(join(SHOUT, name + '.lut'));

/* a painting, or a shouting drawing, in a colour, premultiplied, over its crop */
export function painting(name, colour, disc, shout = false) {
  const from = shout ? SHOUT : MAPS, map = JSON.parse(readFileSync(join(from, name + '.json')));
  const lut = readFileSync(join(from, name + '.lut')), [x, y, w, h] = map.crop, px = new Float32Array(w * h * 4);
  const pal = palette(disc, map.id.toUpperCase(), colour);
  for (const [i, v] of FIXED) pal[i] = v;
  for (let i = 0; i < 4 * w * h; i += 4) {
    const a = lut[i + 3] / 255, k = lut[i + 2] / 255, p = pal[lut[i]], q = pal[lut[i + 1]];
    if (a) for (let c = 0; c < 3; c++) px[i + c] = a * (p[c] * (1 - k) + q[c] * k);
    px[i + 3] = a;
  }
  return {x, y, w, h, px};
}

const load = (file, w, h) => execFileSync('magick', [file, '-resize', `${w}x${h}!`, '-depth', '8', 'rgba:-'], {maxBuffer: 1e9});
const [GW, GH] = [512, 1024];
const FLAT = [[0, 211, 0], [255, 0, 0], [8, 8, 255]]; // behind a life bar's face: beta, alpha, gamma
let glows = {}, hud;

/* one picture: w by h dots, times zoom */
export function picture(kind, frame, art, zoom, backdrop = [14, 14, 18]) {
  const shape = SHAPE[kind], W = Math.round(shape.w * zoom), H = Math.round(shape.h * zoom), out = Buffer.alloc(W * H * 3);
  const glow = kind == 'life' ? null : glows[kind] ??= load(join(HERE, kind == 'team' ? 'glow_team.png' : 'glow.png'), GW, GH);
  if (shape.hud) hud ??= load(join(HERE, 'hud.png'), 315, 480);
  const [fx, fy, fw, turned] = frame, fh = fw * RATIO[kind], fine = 2; // fine by fine samples a dot at least
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const n = Math.max(fine, Math.ceil(fw / (shape.w * zoom))), sum = [0, 0, 0];
    for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) {
      const uv = shape.at((x + (i + 0.5) / n) / zoom, (y + (j + 0.5) / n) / zoom);
      const back = glow ?? FLAT[Math.min(2, 3 * y / H | 0)];
      if (!uv) { for (let c = 0; c < 3; c++) sum[c] += backdrop[c]; continue; }
      if (turned) uv[0] = 1 - uv[0];
      const g = !glow ? 0 : 4 * (Math.min(GH - 1, uv[1] * GH | 0) * GW + Math.max(0, Math.min(GW - 1, uv[0] * GW | 0)));
      const ax = Math.floor(fx + uv[0] * fw - art.x), ay = Math.floor(fy + uv[1] * fh - art.y);
      const at = ax < 0 || ay < 0 || ax >= art.w || ay >= art.h ? -1 : 4 * (ay * art.w + ax), a = at < 0 ? 0 : art.px[at + 3];
      for (let c = 0; c < 3; c++) sum[c] += back[g + c] * (1 - a) + (a ? art.px[at + c] : 0);
    }
    const o = 3 * (y * W + x), h = shape.hud ? 4 * (Math.min(479, y / zoom | 0) * 315 + Math.min(314, x / zoom | 0)) : 0;
    const a = shape.hud ? hud[h + 3] / 255 : 0;
    for (let c = 0; c < 3; c++) out[o + c] = Math.min(255, sum[c] / n / n * (1 - a) + (a ? hud[h + c] * a : 0));
  }
  return {w: W, h: H, px: out};
}

function main(args) {
  const opt = {cols: 8, zoom: 0, colour: 0, disc: join(HERE, '../../../ports/build-dist/disc')};
  const free = [];
  for (let i = 0; i < args.length; i++) if (args[i].startsWith('--')) opt[args[i].slice(2)] = args[++i]; else free.push(args[i]);
  const [kind, file, ...names] = free;
  if (!SHAPE[kind] || !file) { console.error('node sheet.mjs hyper|tag|team|life OUT.png [NAME ...] [--cols N] [--zoom Z] [--colour C] [--art shout|calm] [--disc FOLDER]'); process.exit(2); }
  const list = name => JSON.parse(readFileSync(join(HERE, name + '.json')));
  const which = kind == 'team' ? 'team' : 'hyper', calm = kind == 'life' ? list('life') : list('frames')[which], loud = list('shout')[which];
  const all = names.length ? names : JSON.parse(readFileSync(join(MAPS, 'roster.json')));
  const zoom = +opt.zoom || {hyper: 0.7, tag: 2, team: 1.25, life: 4.5}[kind], cols = Math.min(+opt.cols, all.length);
  const w = Math.round(SHAPE[kind].w * zoom), h = Math.round(SHAPE[kind].h * zoom);
  const rows = Math.max(1, Math.floor(1800 / (h + 4))), pages = Math.ceil(all.length / (rows * cols));
  for (let p = 0; p < pages; p++) {
    const part = all.slice(p * rows * cols, (p + 1) * rows * cols), W = cols * (w + 4), H = Math.ceil(part.length / cols) * (h + 4);
    const px = Buffer.alloc(W * H * 3, 60), text = [];
    part.forEach((name, i) => {
      const X = i % cols * (w + 4) + 2, Y = (i / cols | 0) * (h + 4) + 2;
      const shout = kind != 'life' && (opt.art ? opt.art == 'shout' : hasShout(name));
      const pic = picture(kind, (shout ? loud : calm)[name], painting(name, +opt.colour, resolve(opt.disc), shout), zoom);
      for (let y = 0; y < h; y++) pic.px.copy(px, 3 * ((Y + y) * W + X), 3 * y * w, 3 * (y + 1) * w);
      text.push('-annotate', `+${X + 2}+${Y + h - 3}`, name);
    });
    const to = pages > 1 ? file.replace(/(\.\w+)$/, `_${p + 1}$1`) : file;
    execFileSync('magick', ['-size', `${W}x${H}`, '-depth', '8', 'rgb:-', '-font', 'Arial', '-pointsize', '13', '-fill', 'white', '-undercolor', '#000a', ...text, to], {input: px, maxBuffer: 1e9});
    console.log(to);
  }
}
if (process.argv[1] && resolve(process.argv[1]) == fileURLToPath(import.meta.url)) main(process.argv.slice(2));
