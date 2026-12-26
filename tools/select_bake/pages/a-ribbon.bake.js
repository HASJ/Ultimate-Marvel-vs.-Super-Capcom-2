/* The Ribbon's layers and numbers. */
Bake.page = {
  scenes: 'back, banners (clipped), frames, art, cells, faces, boxes, taken corners, cursors, sprites, plates, badges, foot names, clock',
  layers(th) {
    const none = { team: [], slot: 9, phase: 'browse' }, r = [0, 1], three = [0, 1, 2], out = [
      { n: 'back', sel: '#bg', solid: true }, { n: 'frames', sel: '#mid' }, { n: 'cells', sel: '#cells', hide: '#cells img' }];
    for (const s of r) for (const i of three) for (const k of three)
      out.push({ n: `box${s}${i}_${k}`, w: BW, h: BB - BY, m: 6, draw: e => Bake.svg(e, `<g transform="translate(${-boxX(s, i)} ${-BY})">${box(th, s, i, k === 0 ? none : k === 1 ? { ...none, team: [1, 1, 1] } : { ...none, slot: i })}</g>`) });
    for (const s of r) { out.push({ n: `tag${s}`, w: 1, h: 1, m: 20, draw: e => Bake.svg(e, tag(th, s, 0, 0)) }, { n: `bigtag${s}`, w: 1, h: 1, m: 30, draw: e => Bake.svg(e, `<g transform="scale(${TAG[0][2]})">${tag(th, s, 0, 0)}</g>`) });
      for (const i of three) out.push({ n: `foot${s}${i}`, w: 1, h: 1, m: 110, draw: e => { const f = foot(th, s, i); Bake.svg(e, `<g transform="translate(${-f.x} ${-f.y})">${f.body}</g>`); } }); }
    for (const a of three) out.push({ n: `badge${a}`, w: 1, h: 1, m: 15, draw: e => Bake.svg(e, `<g transform="translate(${-(boxX(0, 0) + BW - 14)} ${-(BY + 15)})">${badge(th, 0, 0, { assist: a })}</g>`) });
    out.push({ n: 'star', w: 1, h: 1, m: 11, draw: e => Bake.svg(e, `<path d="${Themes.star}" transform="scale(9)" fill="#fff"/>`) });
    return [...out, Bake.plate('plate', th, NAME[0][2]), ...Bake.assist(th, PLATE[0]), Bake.clock(th, CLOCK[2])];
    },
  fonts: th => Bake.fonts(th, NAME[0][2], PLATE[0], CLOCK[2]),
  geom(th) {
    const S = [0, 1], T = [0, 1, 2], wide = th === 'panel' ? 7.5 : 4, c = Bake.common(th);
    return { ...c, plate_w: NAME[0][2], assist_w: PLATE[0],
      cells: Bake.byId(n => { const b = document.querySelector(`#cells [data-char="${n}"]`), i = b.firstChild.style, f = v => parseFloat(v); return { side: b.className === 'c' ? 1 : 0, quad: quad[n].flat(), face: [f(b.style.left) + f(i.left), f(b.style.top) + f(i.top), f(i.width), f(i.height)] }; }),
      banner: S.map(s => T.map(i => { const k = s ? 2 - i : i, m = s ? mir : p => p, a = m(G.line[k]), b = m(G.line[k + 1]), cv = P[s].band[i].cv; return { x: parseFloat(cv.style.left), y: 0, w: parseFloat(cv.style.width), h: 610 * (T43 ? 750 / 610 : 1), rows: Bake.rows(s ? b : a, s ? a : b, 0, LOW) }; })),
      banner_face: [.5, .2], banner_zoom: .92, banner_alpha: [.42, 1],
      art: S.map(s => ({ x: s ? 780 : 0, y: 3, w: 500, h: TOP - 3, align: s ? .61 : .39 })),
      art_shadow: Bake.shadow({ chrome: [[0, 0, 2, '#060a1c'], [5, 4, 0, '#060a1c99']], panel: [[2, 0, 0, '#fcfcff'], [-2, 0, 0, '#fcfcff'], [0, -2, 0, '#fcfcff'], [0, 1, 0, '#fcfcff'], [5, 3, 0, '#080815']], jazz: [[0, 0, 7, '#020814']] }[th]),
      spr_shadow: Bake.shadow([[1, 0, 0, c.ink], [-1, 0, 0, c.ink]]),
      box: S.map(s => T.map(i => [boxX(s, i), BY])), badge: [BW - 14, 15], foot: S.map(s => T.map(i => [boxX(s, i) + BW / 2, FLOOR])), spr_scale: SPR,
      name_at: NAME, tag_at: TAG.map(t => t.slice(0, 2)), assist_at: S.map(s => [s ? 1266 - PLATE[0] : 14, PLATE[1], PLATE[0]]), clock_at: CLOCK,
      banner_name: S.map(s => T.map(i => { const f = foot(th, s, i); return { x: f.x, y: f.y, text_y: f.ty, size: f.size, max: f.max }; })), banner_name_fill: th === 'panel' ? '#080815' : th === 'jazz' ? '#fff4d9' : '#fcfcff',
      cursor: [{ w: wide + 5, c: '#080815' }, ...(th === 'panel' ? [{ w: wide + 1.5, c: '#fcfcff' }] : []), { w: th === 'panel' ? 5.5 : wide, c: '#00000000' }, ...(th === 'jazz' ? [{ w: 1, c: '#041123' }] : [])],    // colour 0: the player's
      cursor_star: th === 'chrome' ? 1 : 0, taken_text: { size: 14, fill: th === 'jazz' ? '#041123' : '#ffffff' }, taken_dark: .42,
    };
  },
  draw(D, g, st) {
    const two = [0, 1], T = [0, 1, 2], lerp = (a, b, t) => a + (b - a) * t, pt = (q, i) => [q[i * 2], q[i * 2 + 1]];
    D.layer('back');
    for (const s of two) { const p = st.side[s], done = p.phase === 'done'; T.forEach(i => { const m = p.team[i], b = g.banner[s][i]; if (m) D.banner(m, s, b, b.rows, g.banner_face, g.banner_zoom, g.banner_alpha[+done]); }); }
    D.layer('frames');
    for (const s of two) if (st.side[s].phase !== 'done') D.art(st.side[s], s, g.art[s], g.art_shadow);
    D.layer('cells');
    D.each(g.cells, (c, n) => D.face(n, c.side, c.face, [0, 1, 2, 3].map(i => pt(c.quad, i)), D.takenBy(n).length ? g.taken_dark : 1));
    for (const s of two) { const p = st.side[s]; T.forEach(i => D.layer(`box${s}${i}_${i === p.slot || p.phase === 'done' ? 2 : p.team[i] ? 1 : 0}`, ...g.box[s][i])); }
    for (const s of two) D.layer(`bigtag${s}`, ...g.tag_at[s]);
    D.each(g.cells, (c, n) => D.takenBy(n).forEach(s => {      // a corner of the cell: its lower outer one
      const q = T.concat(3).map(i => pt(c.quad, i)), [a, b, u] = s ? [q[2], q[3], q[1]] : [q[3], q[2], q[0]], f = 25 / Math.hypot(b[0] - a[0], b[1] - a[1]);
      D.poly([a, [lerp(a[0], b[0], f), lerp(a[1], b[1], f)], [lerp(a[0], u[0], .62), lerp(a[1], u[1], .62)]], g.player[s], '#080815', 1.5);
      D.text('name', String(s + 1), lerp(a[0], b[0], f * .3) + (u[0] - a[0]) * .13, a[1] - 3, g.taken_text.size, g.taken_text.fill, null, 'middle'); }));
    const live = two.filter(s => st.side[s].phase !== 'done'), same = live.length === 2 && st.side[0].cur === st.side[1].cur;
    for (const s of live) {
      const [a, b, d, e] = T.concat(3).map(i => pt(g.cells[D.id(st.side[s].cur)].quad, i)), top = [lerp(a[0], b[0], .5), a[1]], low = [lerp(e[0], d[0], .5), s ? d[1] : e[1]];
      for (const k of g.cursor) D.line(same ? s ? [top, b, d, low] : [top, a, e, low] : [a, b, d, e], k.w, k.c === '#00000000' ? g.player[s] : k.c, !same);
      if (g.cursor_star && !same) D.layer('star', s ? a[0] : b[0], b[1]);
      D.layer(`tag${s}`, s ? b[0] - (same ? 2 : 12) : a[0] + (same ? 2 : 12), (s ? b[1] : a[1]) - 5);
    }
    for (const s of two) { const p = st.side[s], done = p.phase === 'done'; T.forEach(i => { const m = p.team[i] ?? (i === p.slot ? p : null); if (m) D.sprite(m, s, ...g.foot[s][i], g.spr_scale, done, g.spr_shadow); });
      D.name('plate', done ? `Player ${s + 1}` : D.label(p.cur), s, ...g.name_at[s]); if (p.phase === 'assist') D.assist(p, ...g.assist_at[s]); }
    for (const s of two) { const p = st.side[s]; p.team.forEach((m, i) => D.layer(`badge${m.assist}`, g.box[s][i][0] + g.badge[0], g.box[s][i][1] + g.badge[1]));
      if (p.phase === 'done') p.team.forEach((m, i) => { const f = g.banner_name[s][i]; D.layer(`foot${s}${i}`, f.x, f.y); D.text('name', D.label(m.name).toUpperCase(), f.x, f.text_y, f.size, g.banner_name_fill, null, 'middle', f.max); }); }
    D.clock(...g.clock_at);
  },
};
// the plate of a name at the foot of a solid banner, as names() draws it: its middle, its shape, its text's place
function foot(th, s, i) {
  const e = document.createElement('div'); e.innerHTML = `<svg>${names(th, { team: T3 }, s)}</svg>`; const g = e.querySelectorAll('g')[i], t = g.querySelector('text'), z = T43 ? 1.3 : 1;
  const o = { x: +t.getAttribute('x'), y: 356 * K, ty: +t.getAttribute('y'), size: +t.getAttribute('font-size'), max: +t.getAttribute('textLength') }; t.remove(); o.body = g.innerHTML; return o;
}
const T3 = [1, 2, 3].map(() => ({ name: 'captain_commando' }));
