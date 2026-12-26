/* The checker's drawer: it draws a scene from a .SEL file and the exported numbers alone, with what the game's own drawer has
   (textured quads, colour and alpha a vertex, flat polygons), so that it shows what the bake loses. The fighters' paintings, faces
   and sprites come from the kit. It is also the reference for the drawer in C: the order is in each page's draw(). */
const Check = (() => {
  const cv = document.createElement('canvas'), x = cv.getContext('2d'), tmp = document.createElement('canvas'), t = tmp.getContext('2d'); let K, pages, L, F, st, art, g;
  // file: { k: texels a stage unit, pages: [{ w, h, px: base64 of RGBA }], layers: { name: { pieces } }, fonts: { name: { size, glyphs } } }
  async function load(file, w, h) {
    K = file.k; L = file.layers; F = file.fonts; cv.width = tmp.width = Math.ceil(w * K - .01); cv.height = tmp.height = Math.round(h * K);
    pages = await Promise.all(file.pages.map(async p => { const c = document.createElement('canvas'); c.width = p.w; c.height = p.h; c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(await (await fetch('data:;base64,' + p.px)).arrayBuffer()), p.w, p.h), 0, 0); return c; }));
  }
  const pieces = (c, l, px, py, sx = 1, sy = sx) => { for (const p of l) c.drawImage(pages[p.page], p.u, p.v, p.w, p.h, px + p.x / K * sx, py + p.y / K * sy, p.w / K * sx, p.h / K * sy); };
  const path = (p, c = x) => { c.beginPath(); p.forEach((q, i) => i ? c.lineTo(...q) : c.moveTo(...q)); c.closePath(); };
  const D = {
    layer(n, px = 0, py = 0, sx = 1, sy = sx, alpha = 1) { if (!L[n]) throw Error('no layer ' + n); x.save(); x.globalAlpha *= alpha; pieces(x, L[n], px, py, sx, sy); x.restore(); },
    tint(n, colour, px, py, sx = 1) { t.save(); t.setTransform(1, 0, 0, 1, 0, 0); t.clearRect(0, 0, tmp.width, tmp.height); t.setTransform(x.getTransform()); pieces(t, L[n], px, py, sx); t.globalCompositeOperation = 'source-in'; t.setTransform(1, 0, 0, 1, 0, 0); t.fillStyle = colour; t.fillRect(0, 0, tmp.width, tmp.height); t.restore(); x.save(); x.resetTransform(); x.drawImage(tmp, 0, 0); x.restore(); },
    within(o, f) { x.save(); x.globalAlpha *= o.alpha ?? 1; if (o.x !== undefined) x.translate(o.x, o.y); if (o.rot) x.rotate(o.rot * Math.PI / 180); if (o.sx !== undefined) x.scale(o.sx, o.sy ?? o.sx); if (o.clip) { path(o.clip); x.clip(); } f(); x.restore(); },
    poly(p, fill, edge, w) { path(p); if (fill) { x.fillStyle = fill; x.fill(); } if (edge) { x.strokeStyle = edge; x.lineWidth = w; x.stroke(); } },
    line(p, w, c, close) { x.beginPath(); p.forEach((q, i) => i ? x.lineTo(...q) : x.moveTo(...q)); if (close) x.closePath(); x.strokeStyle = c; x.lineWidth = w; x.stroke(); },
    ellipse(px, py, rx, ry, c) { x.beginPath(); x.ellipse(px, py, rx, ry, 0, 0, 7); x.fillStyle = c; x.fill(); },
    id: n => parseInt(Kit.ROSTER[n].id, 16), label: Kit.label, takenBy: n => [0, 1].filter(s => st.side[s].team.some(m => m.name === n)), curOf: n => [0, 1].filter(s => st.side[s].phase !== 'done' && st.side[s].cur === n),
    each(a, f) { a.forEach((c, i) => c && f(c, Bake.id[i], i)); },
    filter: l => l.map(s => `drop-shadow(${s.x * K}px ${s.y * K}px ${s.blur * K}px ${s.c})`).join(' '),
    // a painting as wide as a banner wants it: the face's middle at face[] of the box, the face zoom times as wide as the box
    banner(m, s, b, rows, face, zoom, alpha, dark = '') {
      const r = Kit.ROSTER[m.name], [fx, fy, fw] = r.face, f = Kit.flip(m.name, s), k = Math.max(b.w / fw * zoom, b.w / r.w * .8), left = b.x + b.w * face[0] - (f ? r.w - fx : fx) * k, top = b.y + b.h * face[1] - fy * k;
      D.within({ alpha, clip: rows && D.shape(rows) }, () => { x.filter = dark || 'none'; pic(art[m.name + m.colour], left, top, r.w * k, r.h * k, f); });
    },
    shape: rows => [...rows.map(([y, l]) => [l, y]), ...[...rows].reverse().map(([y, , r]) => [r, y])],
    // a whole painting in a box: feet at the bottom, align 0..1 of the room that is left beside it, counted before it is mirrored
    art(p, s, b, shadow) { const r = Kit.ROSTER[p.cur], f = Kit.flip(p.cur, s), k = Math.min(b.w / r.w, b.h / r.h), w = r.w * k, h = r.h * k; x.save(); x.filter = D.filter(shadow); pic(art[p.cur + p.colour], b.x + (b.w - w) * (b.align ?? .5), b.y + b.h - h, w, h, f); x.restore(); },
    face(n, side, r, clip, dark = 1, how = '') { D.within({ clip }, () => { if (dark !== 1 || how) x.filter = how || `grayscale(1) brightness(${dark})`; pic(art['f' + n], ...r, Kit.flip(n, side)); }); },
    sprite(m, s, px, py, scale, pose, shadow = [], how = '') {
      const d = art['s' + (m.name ?? m.cur)], a = pose ? d.anims.taunt ?? d.anims.win ?? d.anims.stand : d.anims.stand, [sx, sy, sw, sh, ox, oy] = d.at[a[pose ? Math.floor(a.length * .6) : 0][0]];
      x.save(); x.filter = [how, D.filter(shadow)].join(' ').trim() || 'none'; x.imageSmoothingEnabled = false; x.translate(px, py); x.scale(s === 0 ? -scale : scale, scale); x.drawImage(d.sheet(m.colour ?? 0), sx, sy, sw, sh, -ox, -oy, sw, sh); x.restore();
    },
    wide: (font, s, size) => { const f = F[font]; let w = 0; for (const c of s) w += f.glyphs[c].adv; return w * size / f.size / K; },
    text(font, s, px, py, size, fill, edge, align = 'start', max = 0) {
      const f = F[font], k = size / f.size, w = D.wide(font, s, size), q = max && w > max ? max / w : 1; let at = align === 'middle' ? -w * q / 2 : align === 'end' ? -w * q : 0;
      const run = (which, colour) => { t.save(); t.setTransform(1, 0, 0, 1, 0, 0); t.clearRect(0, 0, tmp.width, tmp.height); t.setTransform(x.getTransform()); let u = at; for (const c of s) { const l = f.glyphs[c]; if (l[which]) pieces(t, [l[which]], px + u, py, k * q, k); u += l.adv / K * k * q; } if (!f.colour) { t.globalCompositeOperation = 'source-in'; t.setTransform(1, 0, 0, 1, 0, 0); t.fillStyle = colour; t.fillRect(0, 0, tmp.width, tmp.height); } t.restore(); x.save(); x.resetTransform(); x.drawImage(tmp, 0, 0); x.restore(); };
      if (edge && edge !== '#00000000') run('edge', edge); run('fill', fill);
    },
    name(plate, s, side, px, py, w) { const n = g.name, k = w / 320, z = w / g.plate_w; if (side) D.within({ x: px + w, y: py, sx: -z, sy: z }, () => D.layer(plate)); else D.layer(plate, px, py, z); D.text('name', s.toUpperCase(), side ? px + w - n.x * k : px + n.x * k, py + n.y * k, n.size * k, n.fill, n.edge, side ? 'end' : 'start', n.max * k); },
    split(t) { if (t.length < 14) return [t]; const p = t.split(' '); let best = [t], v = 1e9; for (let i = 1; i < p.length; i++) { const a = p.slice(0, i).join(' '), b = p.slice(i).join(' '), m = Math.max(a.length, b.length); if (m < v) { v = m; best = [a, b]; } } return best; },
    assist(p, px, py, w) {
      const a = g.assist, k = w / 480, z = w / g.assist_w; D.layer('assist', px, py, z);
      Kit.ROSTER[p.cur].assists.forEach(([move, type], i) => { const on = +(i === p.assist), cx = px + (a.cell + i * a.step) * k, l = D.split(move), two = l.length > 1; D.layer(on ? 'assist_on' : 'assist_cell', px + i * a.step * k, py, z);
        D.tint('assist_dot', Themes.TYPE[type], cx + a.dot[0] * k, py + a.dot[1] * k, z); D.layer('assist_ring', cx + a.dot[0] * k, py + a.dot[1] * k, z); D.text('sign', '\u03b1\u03b2\u03b3'[i], cx + a.sign[0] * k, py + a.sign[1] * k, a.sign[2] * k, '#fff', '#080815', 'middle');
        l.forEach((s, j) => D.text('assist', s, cx + a.text_x * k, py + a.text_y[two ? j + 1 : 0] * k, a.size[+two] * k, a.fill[on], a.edge[on], 'start', a.max * k)); });
    },
    clock(px, py, size, digits = st.time ?? SEC()) { const c = g.clock, k = size / 72; D.layer('clock', px, py); D.within({ x: px + size / 2, y: py + size / 2, sx: k }, () => { for (let i = 0; i < c.ticks; i++) if (digits === '\u221e' || i / c.ticks < digits / 99) D.within({ x: 0, y: 0, rot: i * 360 / c.ticks }, () => D.poly([[-c.tick_w / 2, -c.tick_r], [c.tick_w / 2, -c.tick_r], [c.tick_w / 2, -c.tick_r + (i % 5 ? 1 : 1.7) * c.tick_len], [-c.tick_w / 2, -c.tick_r + (i % 5 ? 1 : 1.7) * c.tick_len]], c.tick)); D.text('clock', String(digits), 0, c.y, c.size, '#fff', null, 'middle'); }); },
    // the unit square of a cell bent on to four corners (nw, ne, se, sw), as the drawer does: cut in n x n
    warp(q, r, f, n = 6) { const m = D.bend(q), box = r; for (let i = 0; i < n; i++) for (let j = 0; j < n; j++) { const u0 = box[0] + box[2] * i / n, v0 = box[1] + box[3] * j / n, u1 = u0 + box[2] / n, v1 = v0 + box[3] / n, a = m(u0, v0), b = m(u1, v0), c = m(u1, v1), d = m(u0, v1);
      for (const [p0, p1, p2, w] of [[a, b, d, 0], [c, d, b, 1]]) { x.save(); const mx = (p0[0] + p1[0] + p2[0]) / 3, my = (p0[1] + p1[1] + p2[1]) / 3; path([p0, p1, p2].map(([X, Y]) => { const l = Math.hypot(X - mx, Y - my) || 1; return [X + (X - mx) / l * .45, Y + (Y - my) / l * .45]; })); x.clip();
        const du = u1 - u0, dv = v1 - v0, A = w ? [(p0[0] - p1[0]) / du, (p0[1] - p1[1]) / du, (p0[0] - p2[0]) / dv, (p0[1] - p2[1]) / dv] : [(p1[0] - p0[0]) / du, (p1[1] - p0[1]) / du, (p2[0] - p0[0]) / dv, (p2[1] - p0[1]) / dv], o = w ? [u1, v1] : [u0, v0]; x.transform(...A, p0[0] - A[0] * o[0] - A[2] * o[1], p0[1] - A[1] * o[0] - A[3] * o[1]); f(); x.restore(); } } },
    bend(q, S = 80) { const [[x0, y0], [x1, y1], [x2, y2], [x3, y3]] = q, a = x1 - x2, b = x3 - x2, c = x0 - x1 + x2 - x3, d = y1 - y2, e = y3 - y2, f = y0 - y1 + y2 - y3, k = a * e - b * d, G = (c * e - b * f) / k, H = (a * f - c * d) / k; return (u, v) => { u /= S; v /= S; const w = G * u + H * v + 1; return [((x1 - x0 + G * x1) * u + (x3 - x0 + H * x3) * v + x0) / w, ((y1 - y0 + G * y1) * u + (y3 - y0 + H * y3) * v + y0) / w]; }; },
    ctx: () => x,
  };
  const SEC = () => { const s = { 'a-ribbon': 42, 'b-globe': 47, 'c-panels': 42, 'd-reels': 99 }; return s[location.pathname.split('/').pop().replace('.html', '')]; };
  function pic(im, px, py, w, h, flip) { x.save(); x.imageSmoothingQuality = 'high'; if (flip) { x.translate(2 * px + w, 0); x.scale(-1, 1); } x.drawImage(im, px, py, w, h); x.restore(); }
  async function draw(geom, state) {
    g = geom; st = state; art = {}; const get = async (k, p) => { art[k] = await p; };
    await Promise.all(Object.keys(Kit.ROSTER).map(n => { const i = new Image(); i.src = Kit.face(n); return get('f' + n, i.decode().then(() => i)); }));
    for (const p of st.side) for (const m of [...p.team, { name: p.cur, colour: p.colour }]) { await get(m.name + m.colour, Kit.painting(m.name, m.colour)); await get('s' + m.name, Kit.sprite(m.name)); }
    x.setTransform(1, 0, 0, 1, 0, 0); x.clearRect(0, 0, cv.width, cv.height); x.setTransform(K, 0, 0, K, 0, 0); Bake.page.draw(D, g, st);
    cv.style.cssText = `position:fixed;left:0;top:0;z-index:999;width:${cv.width / devicePixelRatio}px;height:${cv.height / devicePixelRatio}px`; document.body.append(cv);
  }
  return { load, draw, off: () => cv.remove() };
})();
