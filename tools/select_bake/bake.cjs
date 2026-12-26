// Bakes the select screens' art out of the pages in pages/. Run by hand after a page changed; format.md says what comes out.
//   NODE_PATH=<folder with playwright-core> node bake.cjs CHROMIUM ART [--only a-ribbon,chrome] [--check FOLDER] [--no-bake]
// CHROMIUM is the browser's executable, ART the folder with paint/, face/ and sprite/ (outside the repo). The browser is headless.
const fs = require('node:fs'), path = require('node:path'), zlib = require('node:zlib'), crypto = require('node:crypto'), {pathToFileURL} = require('node:url');
const {chromium} = require('playwright-core');
const PAGES = ['a-ribbon', 'b-globe', 'c-panels', 'd-reels'], LAYOUTS = ['ribbon', 'globe', 'spread', 'reels'], THEMES = ['chrome', 'panel', 'jazz'];
const ASPECTS = [{n: '169', w: 1280, h: 720, k: 4 / 3}, {n: '43', w: 1280, h: 960, k: 1}];     // k: texels a stage unit; two texels a game pixel in both
const SCENES = ['browse', 'picked', 'two', 'full'];
const [, , EXE, ART, ...rest] = process.argv, opt = n => rest.includes(n) ? rest[rest.indexOf(n) + 1] ?? '' : null;
const only = (opt('--only') ?? '').split(',').filter(Boolean), check = opt('--check'), OUT = path.join(__dirname, 'out'), SEL = path.join(__dirname, 'selects');
const wanted = (list) => { const l = list.filter(v => only.includes(v)); return l.length ? l : list; };

// ---- pictures
function png(buf) {     // 8 bit RGB or RGBA, as the browser writes them
    let at = 8, w, h, ch; const idat = [];
    while (at < buf.length) { const n = buf.readUInt32BE(at), t = buf.toString('latin1', at + 4, at + 8), d = buf.subarray(at + 8, at + 8 + n); at += n + 12; if (t === 'IHDR') { w = d.readUInt32BE(0); h = d.readUInt32BE(4); ch = d[9] === 6 ? 4 : 3; if (d[8] !== 8 || d[12]) throw Error('png'); } else if (t === 'IDAT') idat.push(d); }
    const raw = zlib.inflateSync(Buffer.concat(idat)), row = w * ch, out = Buffer.alloc(w * h * 4); let prev = Buffer.alloc(row);
    for (let y = 0; y < h; y++) {
        const f = raw[y * (row + 1)], cur = raw.subarray(y * (row + 1) + 1, (y + 1) * (row + 1));
        for (let i = 0; i < row; i++) { const a = i >= ch ? cur[i - ch] : 0, b = prev[i], c = i >= ch ? prev[i - ch] : 0; let p = 0; if (f === 1) p = a; else if (f === 2) p = b; else if (f === 3) p = (a + b) >> 1; else if (f === 4) { const q = a + b - c, x = Math.abs(q - a), z = Math.abs(q - b), v = Math.abs(q - c); p = x <= z && x <= v ? a : z <= v ? b : c; } cur[i] = cur[i] + p & 255; }
        prev = cur; for (let i = 0; i < w; i++) { const o = (y * w + i) * 4; for (let c = 0; c < 3; c++) out[o + c] = cur[i * ch + c]; out[o + 3] = ch === 4 ? cur[i * ch + 3] : 255; }
    }
    return {w, h, px: out};
}
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
// A slow gradient: neighbours close in colour, but not all the same. Not in near black (see ports/port/nl/bake_hud.cjs).
function gradient(px, w, h, x, y, dark) {
    const i = (y * w + x) * 4; let most = 0; if (Math.max(px[i], px[i + 1], px[i + 2]) <= dark) return false;
    for (const [dx, dy] of [[-1, 0], [1, 0], [0, -1], [0, 1], [-2, 0], [2, 0], [0, -2], [0, 2]]) { const nx = x + dx, ny = y + dy; if (nx < 0 || ny < 0 || nx >= w || ny >= h) return false; const j = (ny * w + nx) * 4; for (let c = 0; c < 4; c++) most = Math.max(most, Math.abs(px[i + c] - px[j + c])); }
    return most > 0 && most <= 24;
}
// A flat colour that 16 levels a channel miss by far: After Hours' navy (10 24 44) would come out purple (17 17 51).
function missed(px, w, h, x, y) {
    const i = (y * w + x) * 4; if (px[i + 3] < 255 || ![0, 1, 2].some(c => Math.abs(Math.round(px[i + c] / 17) * 17 - px[i + c]) >= 5)) return false;
    return [[-1, 0], [1, 0], [0, -1], [0, 1]].every(([dx, dy]) => { const nx = x + dx, ny = y + dy, j = (ny * w + nx) * 4; return nx < 0 || ny < 0 || nx >= w || ny >= h || [0, 1, 2, 3].every(c => Math.abs(px[i + c] - px[j + c]) <= 2); });
}
function bleed(px, w, h) {      // clear texels take the colour of the art beside them
    for (let pass = 0; pass < 2; pass++) { const from = Buffer.from(px);
        for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const i = (y * w + x) * 4; if (from[i + 3] || from[i] || from[i + 1] || from[i + 2]) continue; let n = 0, r = 0, g = 0, b = 0;
            for (let ny = Math.max(y - 1, 0); ny <= Math.min(y + 1, h - 1); ny++) for (let nx = Math.max(x - 1, 0); nx <= Math.min(x + 1, w - 1); nx++) { const j = (ny * w + nx) * 4, k = pass ? +(from[j] + from[j + 1] + from[j + 2] > 0) : from[j + 3]; n += k; r += from[j] * k; g += from[j + 1] * k; b += from[j + 2] * k; }
            if (n) { px[i] = Math.round(r / n); px[i + 1] = Math.round(g / n); px[i + 2] = Math.round(b / n); } } }
}
function half(px, w, h) {
    const W = w / 2, H = h / 2, out = Buffer.alloc(W * H * 4);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { let a = 0, r = 0, g = 0, b = 0, R = 0, G = 0, B = 0; for (const j of [(y * 2 * w + x * 2) * 4, (y * 2 * w + x * 2 + 1) * 4, ((y * 2 + 1) * w + x * 2) * 4, ((y * 2 + 1) * w + x * 2 + 1) * 4]) { const k = px[j + 3]; a += k; r += px[j] * k; g += px[j + 1] * k; b += px[j + 2] * k; R += px[j]; G += px[j + 1]; B += px[j + 2]; }
        const o = (y * W + x) * 4; out[o] = a ? r / a : R / 4; out[o + 1] = a ? g / a : G / 4; out[o + 2] = a ? b / a : B / 4; out[o + 3] = a / 4; }
    return out;
}
function texels(px, w, h, solid) {
    const out = Buffer.alloc(w * h * 2);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const i = (y * w + x) * 4, d = gradient(px, w, h, x, y, solid ? 6 : 32) || (!solid && missed(px, w, h, x, y)) ? (BAYER[(y & 3) * 4 + (x & 3)] + .5) / 16 : .5, q = (c, m) => Math.min(m, Math.floor(px[i + c] * m / 255 + d));
        out.writeUInt16LE(solid ? q(0, 31) << 11 | q(1, 63) << 5 | q(2, 31) : Math.round(px[i + 3] / 17) << 12 | q(0, 15) << 8 | q(1, 15) << 4 | q(2, 15), (y * w + x) * 2); }
    return out;
}
function rgba(t, w, h, solid) { const o = Buffer.alloc(w * h * 4); for (let i = 0; i < w * h; i++) { const v = t.readUInt16LE(i * 2); if (solid) { o[i * 4] = (v >> 11) * 255 / 31; o[i * 4 + 1] = (v >> 5 & 63) * 255 / 63; o[i * 4 + 2] = (v & 31) * 255 / 31; o[i * 4 + 3] = 255; } else { o[i * 4] = (v >> 8 & 15) * 17; o[i * 4 + 1] = (v >> 4 & 15) * 17; o[i * 4 + 2] = (v & 15) * 17; o[i * 4 + 3] = (v >> 12) * 17; } } return o; }

// ---- the atlas
const SIDE = 2048, TILE = 128;
// an image { w, h, px } whose upper left texel is ox, oy from the layer's origin, cut in pieces without the empty tiles
function cut(im, ox, oy, solid) {
    const any = (x0, y0, x1, y1) => { let a = x1, b = y1, c = -1, d = -1; for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) if (im.px[(y * im.w + x) * 4 + 3] > 5) { if (x < a) a = x; if (x > c) c = x; if (y < b) b = y; if (y > d) d = y; } return c < 0 ? null : [a, b, c + 1, d + 1]; };
    const piece = ([x0, y0, x1, y1]) => ({im, sx: x0, sy: y0, w: x1 - x0, h: y1 - y0, x: ox + x0, y: oy + y0, solid});
    if (solid) return [piece([0, 0, im.w, im.h])];
    const all = any(0, 0, im.w, im.h); if (!all) return []; if ((all[2] - all[0]) * (all[3] - all[1]) < 400 * 400) return [piece(all)];
    const out = [];
    for (let y = all[1]; y < all[3]; y += TILE) { let run = null; const y1 = Math.min(y + TILE, all[3]);
        for (let x = all[0]; x < all[2]; x += TILE) { const x1 = Math.min(x + TILE, all[2]); if (any(x, y, x1, y1)) run = run ? [run[0], y, x1, y1] : [x, y, x1, y1]; else if (run) { out.push(run); run = null; } }
        if (run) out.push(run); }
    return out.map(r => { const t = any(...r); return piece([r[0], t[1], r[2], t[3]]); });
}
function atlas(pieces) {        // gives every piece its page, u and v; equal pieces share a place
    const seen = new Map(), list = [], pages = [];
    for (const p of pieces) { const H = crypto.createHash('sha1').update(`${p.w}x${p.h}x${+!!p.solid}`); for (let y = 0; y < p.h; y++) { const o = ((p.sy + y) * p.im.w + p.sx) * 4; H.update(p.im.px.subarray(o, o + p.w * 4)); } const k = H.digest('hex'); if (seen.has(k)) p.same = seen.get(k); else { seen.set(k, p); list.push(p); } }
    for (const solid of [true, false]) { let page = null, x = 0, y = 0, row = 0;
        for (const p of list.filter(q => !!q.solid === solid).sort((a, b) => b.h - a.h || b.w - a.w)) { const w = p.w + 5 & ~1, h = p.h + 5 & ~1; if (w > SIDE || h > SIDE) throw Error(`too large: ${p.w} x ${p.h}`);
            if (page && x + w > SIDE) { x = 0; y += row; row = 0; } if (!page || y + h > SIDE) { page = {solid, w: SIDE, h: 0, list: []}; pages.push(page); x = y = row = 0; }
            p.page = pages.length - 1; p.u = x + 2; p.v = y + 2; page.list.push(p); x += w; row = Math.max(row, h); page.h = Math.max(page.h, y + h); } }
    for (const p of pieces) if (p.same) { p.page = p.same.page; p.u = p.same.u; p.v = p.same.v; }
    for (const g of pages) { let h = 64; while (h < g.h) h *= 2; g.h = h; g.px = Buffer.alloc(g.w * h * 4);
        for (const p of g.list) for (let y = -2; y < p.h + 2; y++) for (let x = -2; x < p.w + 2; x++) { let sx = p.sx + x, sy = p.sy + y; if (g.solid) { sx = Math.min(Math.max(sx, 0), p.im.w - 1); sy = Math.min(Math.max(sy, 0), p.im.h - 1); } else if (sx < 0 || sy < 0 || sx >= p.im.w || sy >= p.im.h) continue; const i = (sy * p.im.w + sx) * 4, o = ((p.v + y) * g.w + p.u + x) * 4; for (let c = 0; c < 4; c++) g.px[o + c] = p.im.px[i + c]; }
        if (!g.solid) bleed(g.px, g.w, g.h); }
    return pages;
}

// ---- the file
function write(file, sets) {
    const pages = [], layers = [], pieces = [], fonts = [], glyphs = []; let texel = 0;
    const put = (p, base) => { const b = Buffer.alloc(14); b[0] = base + p.page; [p.u, p.v, p.w, p.h].forEach((v, i) => b.writeUInt16LE(v, 2 + i * 2)); b.writeInt16LE(p.x, 10); b.writeInt16LE(p.y, 12); pieces.push(b); return pieces.length - 1; };
    sets.forEach((set, aspect) => { const base = pages.length;
        for (const g of set.pages) { const raw = Buffer.concat([texels(g.px, g.w, g.h, g.solid), texels(half(g.px, g.w, g.h), g.w / 2, g.h / 2, g.solid)]), data = zlib.deflateRawSync(raw, {level: 9}); texel += raw.length; pages.push({aspect, g, raw: raw.length, data}); }
        for (const l of set.layers) { const b = Buffer.alloc(28), first = pieces.length; if (l.n.length > 13) throw Error('name ' + l.n); b.write(l.n, 0, 'latin1'); b[14] = aspect; b[15] = +!!l.solid; l.pieces.forEach(p => put(p, base)); b.writeUInt16LE(first, 16); b.writeUInt16LE(l.pieces.length, 18);
            const x = Math.min(...l.pieces.map(p => p.x)), y = Math.min(...l.pieces.map(p => p.y)); [x, y, Math.max(...l.pieces.map(p => p.x + p.w)) - x, Math.max(...l.pieces.map(p => p.y + p.h)) - y].forEach((v, i) => b.writeInt16LE(Number.isFinite(v) ? v : 0, 20 + i * 2)); layers.push(b); }
        for (const f of set.fonts) { const b = Buffer.alloc(16); b.write(f.n, 0, 'latin1'); b[8] = aspect; b[9] = +!!f.colour; b.writeUInt16LE(Math.round(f.size * set.k * 16), 10); b.writeUInt16LE(glyphs.length, 12); b.writeUInt16LE(f.glyphs.length, 14); fonts.push(b);
            for (const c of f.glyphs) { const o = Buffer.alloc(8); o.writeUInt16LE(c.code, 0); o.writeUInt16LE(Math.round(c.adv * set.k * 16), 2); o.writeUInt16LE(c.fill[0] ? put(c.fill[0], base) : 65535, 4); o.writeUInt16LE(c.edge[0] ? put(c.edge[0], base) : 65535, 6); glyphs.push(o); } }
    });
    const head = Buffer.alloc(16); head.write('SEL1', 0, 'latin1'); [pages.length, layers.length, pieces.length, fonts.length, glyphs.length].forEach((v, i) => head.writeUInt16LE(v, 4 + i * 2));
    let at = 16 + pages.length * 20 + layers.length * 28 + pieces.length * 14 + fonts.length * 16 + glyphs.length * 8;
    const dir = pages.map(p => { const b = Buffer.alloc(20); b[0] = p.aspect; b[1] = p.g.solid ? 0 : 1; b.writeUInt16LE(p.g.w, 2); b.writeUInt16LE(p.g.h, 4); b.writeUInt32LE(at, 8); b.writeUInt32LE(p.data.length, 12); b.writeUInt32LE(p.raw, 16); at += p.data.length; return b; });
    const all = Buffer.concat([head, ...dir, ...layers, ...pieces, ...fonts, ...glyphs, ...pages.map(p => p.data)]); fs.mkdirSync(SEL, {recursive: true}); fs.writeFileSync(file, all);
    console.log(`${path.basename(file)}: ${all.length} bytes, ${texel} unpacked; ${layers.length} layers, ${pieces.length} pieces, ${pages.map(p => (p.aspect ? '4:3 ' : '16:9 ') + p.g.h + (p.g.solid ? ' solid' : '')).join(', ')}`);
}
function read(file, aspect) {   // what the checker's drawer takes: read back from the file, so that the file is what is checked
    const b = fs.readFileSync(file), n = [0, 1, 2, 3, 4].map(i => b.readUInt16LE(4 + i * 2)), at = [16]; [20, 28, 14, 16, 8].forEach((s, i) => at.push(at[i] + n[i] * s)); const str = (o, l) => b.toString('latin1', o, o + l).replace(/\0.*$/, '');
    const piece = i => { if (i === 65535) return null; const o = at[2] + i * 14, [u, v, w, h] = [2, 4, 6, 8].map(k => b.readUInt16LE(o + k)); return {page: b[o], u, v, w, h, x: b.readInt16LE(o + 10), y: b.readInt16LE(o + 12)}; }, map = {};
    const pages = []; for (let i = 0; i < n[0]; i++) { const o = at[0] + i * 20; if (b[o] !== aspect) continue; map[i] = pages.length; const w = b.readUInt16LE(o + 2), h = b.readUInt16LE(o + 4), off = b.readUInt32LE(o + 8), raw = zlib.inflateRawSync(b.subarray(off, off + b.readUInt32LE(o + 12))); pages.push({w, h, px: rgba(raw, w, h, b[o + 1] === 0).toString('base64')}); }
    const fix = p => p && {...p, page: map[p.page]}, layers = {}, fonts = {};
    for (let i = 0; i < n[1]; i++) { const o = at[1] + i * 28; if (b[o + 14] === aspect) layers[str(o, 14)] = Array.from({length: b.readUInt16LE(o + 18)}, (_, k) => fix(piece(b.readUInt16LE(o + 16) + k))); }
    for (let i = 0; i < n[3]; i++) { const o = at[3] + i * 16; if (b[o + 8] !== aspect) continue; const g = {}; for (let k = 0; k < b.readUInt16LE(o + 14); k++) { const q = at[4] + (b.readUInt16LE(o + 12) + k) * 8; g[String.fromCharCode(b.readUInt16LE(q))] = {adv: b.readUInt16LE(q + 2) / 16, fill: fix(piece(b.readUInt16LE(q + 4))), edge: fix(piece(b.readUInt16LE(q + 6)))}; } fonts[str(o, 8)] = {size: b.readUInt16LE(o + 10) / 16 / ASPECTS[aspect].k, colour: b[o + 9] === 1, glyphs: g}; }
    return {k: ASPECTS[aspect].k, pages, layers, fonts};
}

// ---- capture
async function open(browser, name, theme, a, scene = 'browse') {
    const page = await browser.newPage({viewport: {width: a.w, height: a.h}, deviceScaleFactor: a.k}); page.on('pageerror', e => { throw Error(`${name}: ${e.stack}`); });
    await page.goto(`${pathToFileURL(path.join(__dirname, 'pages', name + '.html'))}?still&bare&theme=${theme}&scene=${scene}&aspect=${a.n}&art=${encodeURIComponent(pathToFileURL(ART + '/').href)}`, {waitUntil: 'networkidle'});
    await page.addScriptTag({url: pathToFileURL(path.join(__dirname, 'pages', 'bake.js')).href}); await page.addScriptTag({url: pathToFileURL(path.join(__dirname, 'pages', name + '.bake.js')).href}); await page.waitForTimeout(300); return page;
}
const shoot = async (page, clear) => png(await page.screenshot({omitBackground: clear, animations: 'allow'}));
async function capture(page, theme, a) {
    const list = await page.evaluate(th => { window._l = Bake.page.layers(th); window._f = Bake.page.fonts(th); return _l.map(({draw, set, ...l}) => l); }, theme), set = {k: a.k, layers: [], fonts: []};
    for (const [i, l] of list.entries()) if (l.w === undefined) { const o = await page.evaluate(i => { _l[i].set?.(true); Bake.only(_l[i]); return _l[i].origin?.() ?? [0, 0]; }, i); let im = await shoot(page, true); const [ox, oy] = o.map(v => Math.round(v * a.k));
        if (l.solid) for (let j = 0; j < im.px.length; j += 4) { const q = im.px[j + 3] / 255; for (let c = 0; c < 3; c++) im.px[j + c] = im.px[j + c] * q + parseInt((l.under ?? '#080815').slice(1 + c * 2, 3 + c * 2), 16) * (1 - q); im.px[j + 3] = 255; }
        let ry = 0; if (l.rows) { ry = Math.floor(l.rows[0] * a.k); const h = Math.min(im.h, Math.ceil(l.rows[1] * a.k)) - ry; im = {w: im.w, h, px: im.px.subarray(ry * im.w * 4, (ry + h) * im.w * 4)}; }
        if (l.crop) { const [x0, y0, x1, y1] = l.crop.map((v, i) => Math[i < 2 ? 'floor' : 'ceil'](v * a.k)), w = Math.min(im.w, x1) - x0, h = Math.min(im.h, y1) - y0, c = Buffer.alloc(w * h * 4); for (let r = 0; r < h; r++) im.px.copy(c, r * w * 4, ((y0 + r) * im.w + x0) * 4, ((y0 + r) * im.w + x0 + w) * 4); set.layers.push({...l, pieces: cut({w, h, px: c}, x0 - ox, y0 - oy, l.solid)}); continue; }
        set.layers.push({...l, pieces: cut(im, -ox, ry - oy, l.solid)}); await page.evaluate(i => _l[i].set?.(false), i); }
    // the parts and the glyphs: many to a picture, each origin on a whole texel (every 3 units)
    const fonts = await page.evaluate(() => { window._p = _l.filter(l => l.w !== undefined); const parts = _p.map(l => [l.w, l.h, l.m]); return {parts, fonts: _f.map((f, i) => ({n: f.n, size: f.size, colour: !!f.colour, glyphs: [...f.chars].map(c => { const adv = Bake.width(f, c), g = {code: c.charCodeAt(0), adv, fill: -1, edge: -1}; if (c !== ' ') for (const w of ['fill', 'edge']) if (w === 'fill' || f.edge) { g[w] = _p.length; _p.push(Bake.glyph(f, c, w === 'edge')); const m = Math.ceil(f.size * .45 + (f.edge || 4)); parts.push([adv, 1, m, f.size]); } return g; })}))}; });
    const box = fonts.parts.map(([w, h, m, size]) => ({l: m, t: size ? m + size * .9 : m, w: w + 2 * m, h: h + 2 * m + (size ? size : 0)})), cuts = []; let at = [], x = 0, y = 0, row = 0;
    const sheet = async () => { if (!at.length) return; await page.evaluate(a => Bake.lay(a.map(v => _p[v[0]]), a.map(v => [v[1], v[2]])), at); const im = await shoot(page, true); for (const [i, px, py] of at) { const b = box[i], k = a.k, x0 = Math.max(0, Math.round((px - b.l) * k)), y0 = Math.max(0, Math.round((py - b.t) * k)), w = Math.min(im.w - x0, Math.ceil(b.w * k)), h = Math.min(im.h - y0, Math.ceil(b.h * k)), c = Buffer.alloc(w * h * 4); for (let r = 0; r < h; r++) im.px.copy(c, r * w * 4, ((y0 + r) * im.w + x0) * 4, ((y0 + r) * im.w + x0 + w) * 4); cuts[i] = {im: {w, h, px: c}, ox: x0 - Math.round(px * k), oy: y0 - Math.round(py * k)}; } at = []; x = y = row = 0; };
    for (const i of box.keys()) { const b = box[i]; if (x + b.w > a.w) { x = 0; y += row; row = 0; } if (y + b.h > a.h) await sheet(); at.push([i, Math.ceil((x + b.l) / 3) * 3, Math.ceil((y + b.t) / 3) * 3]); x += b.w + 3; row = Math.max(row, b.h + 3); }
    await sheet(); let n = 0; for (const l of list) if (l.w !== undefined) { const c = cuts[n++]; set.layers.push({...l, solid: false, pieces: cut(c.im, c.ox, c.oy)}); }
    set.fonts = fonts.fonts.map(f => ({...f, glyphs: f.glyphs.map(g => { const one = i => i < 0 ? [] : cut(cuts[i].im, cuts[i].ox, cuts[i].oy); return {...g, fill: one(g.fill), edge: one(g.edge)}; })}));
    set.pages = atlas([...set.layers.flatMap(l => l.pieces), ...set.fonts.flatMap(f => f.glyphs.flatMap(g => [...g.fill, ...g.edge]))]); return set;
}

module.exports = {read, open, ASPECTS};
if (require.main === module) (async () => {
    const browser = await chromium.launch({executablePath: EXE, headless: true, args: ['--allow-file-access-from-files']}), geoms = fs.existsSync(path.join(OUT, 'geom.json')) ? JSON.parse(fs.readFileSync(path.join(OUT, 'geom.json'))) : {}; fs.mkdirSync(OUT, {recursive: true});
    try {
        for (const name of wanted(PAGES)) { const layout = LAYOUTS[PAGES.indexOf(name)];
            { const page = await open(browser, name, 'chrome', ASPECTS[0]); (geoms.places ??= {})[layout] = await page.evaluate(() => Bake.places()); await page.close(); }     // the cursor's way is one for both aspects and all themes
            for (const theme of wanted(THEMES)) { const file = path.join(SEL, `${layout}-${theme}.SEL`), sets = [];
                if (opt('--no-bake') === null) { for (const a of ASPECTS) { const page = await open(browser, name, theme, a); (geoms[layout] ??= {})[`${theme}-${a.n}`] = await page.evaluate(th => Bake.page.geom(th), theme); sets.push(await capture(page, theme, a)); await page.close(); } write(file, sets); fs.writeFileSync(path.join(OUT, 'geom.json'), JSON.stringify(geoms)); }
                if (check) for (const [ai, a] of ASPECTS.entries()) { const data = read(file, ai); fs.mkdirSync(check, {recursive: true});
                    for (const scene of wanted(SCENES)) { const page = await open(browser, name, theme, a, scene); await page.addScriptTag({url: pathToFileURL(path.join(__dirname, 'pages', 'check.js')).href}); await page.waitForTimeout(400); const mock = await page.screenshot();
                        await page.evaluate(async ([d, w, h, g]) => { await Check.load(d, w, h); await Check.draw(g, Kit.state); }, [data, a.w, a.h, geoms[layout][`${theme}-${a.n}`]]); const mine = await page.screenshot(), A = png(mock), B = png(mine); let sum = 0, bad = 0;
                        for (let i = 0; i < A.px.length; i += 4) { const d = Math.max(Math.abs(A.px[i] - B.px[i]), Math.abs(A.px[i + 1] - B.px[i + 1]), Math.abs(A.px[i + 2] - B.px[i + 2])); sum += d; if (d > 48) bad++; }
                        const n = path.join(check, `${layout}-${theme}-${scene}-${a.n}`); fs.writeFileSync(n + '-mock.png', mock); fs.writeFileSync(n + '-baked.png', mine); console.log(`${path.basename(n)}: mean ${(sum / A.w / A.h).toFixed(2)}, off by more than 48: ${(bad / A.w / A.h * 100).toFixed(2)}%`); await page.close(); } } } }
        if (!only.length || opt('--tables') !== null) require('./tables.cjs')(geoms, OUT);
    } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exit(1); });
