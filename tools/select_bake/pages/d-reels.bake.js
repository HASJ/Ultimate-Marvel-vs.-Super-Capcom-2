/* The Reels' layers and numbers. */
{
  const S = [0, 1], T = [0, 1, 2], NW = T43 ? 540 : 296, AW = T43 ? 560 : 392, reel = ['top', 'bot'], btn = r => [...$(reel[r]).children], TY = [0, FLOOR];
  const css = document.createElement('style'); css.textContent = '#stage.noblack .card::before{display:none!important}#stage.onlyblack .card .in{visibility:hidden!important}'; document.head.append(css);
  // no cursor and nobody taken but these: { index of a cell: [data-cur, data-in] }, in the reel r
  const cells = (r, o) => on => { for (const q of S) btn(q).forEach((b, i) => { if (on) { b._w ??= [b.dataset.cur, b.dataset.in]; [b.dataset.cur, b.dataset.in] = q === r && o[i] || ['', '']; } else if (b._w) { [b.dataset.cur, b.dataset.in] = b._w; delete b._w; } }); reels(); };
  const strips = now => on => HALF.forEach(h => h.strips.forEach(t => { if (on) { t._w = t.d.className; t.d.className = now ? 'strip now' : 'strip'; } else t.d.className = t._w; }));
  const cardX = (r, i) => () => [i * 1280 / 28 + parseFloat(btn(r)[i].querySelector('.card').style.left), TY[r]], all = (...f) => on => f.forEach(g => g(on)), cls = c => on => stage.classList.toggle(c, on), stage = $('stage');
  Bake.page = {
    layers(th) {
      const rows = [TOP, FLOOR], ink = th === 'jazz' ? '#041123' : '#080815', sel = (r, i) => `#${reel[r]} button:nth-child(${i + 1})`, out = [
        { n: 'strips', sel: '#halves,#motif', set: strips(false), solid: true, rows, under: ink }, { n: 'strips_now', sel: '#halves,#motif', set: strips(true), solid: true, rows, under: ink }, { n: 'strips_done', sel: '#halves', set: strips(false), solid: true, rows, under: ink },
        { n: 'lines', sel: '#lines', hide: '.words' }, { n: 'words', sel: '#lines .words' }];
      for (const i of T) for (const now of S) out.push({ n: `num${i}_${now}`, w: 200, h: 240, m: 0, draw: e => { e.innerHTML = `<div class="ban ${now ? 'now' : ''}" style="left:0;top:0;width:200px;height:260px;overflow:visible"><b style="left:100px">${i + 1}</b></div>`; } });
      for (const s of S) out.push({ n: `foot${s}`, sel: `#banners .s${s} .foot`, set: on => HALF[s].strips.forEach(t => t.f.classList.toggle('solid', on)) });
      for (const r of S) { out.push({ n: `rail${r}`, sel: '#' + reel[r], hide: `#${reel[r]} button`, origin: () => [0, TY[r]] });
        for (const k of T) { const o = { 5: [['1', '2', '12'][k], ''] }, got = { 5: ['', ['1', '2', '12'][k]] };
          out.push({ n: `open${k}_${r}`, sel: sel(r, 5), hide: '.card img,.card s,.card em', set: cells(r, o), origin: cardX(r, 5) }, { n: `got${k}_${r}`, sel: sel(r, 5) + ' em', set: cells(r, got), origin: cardX(r, 5) });
          if (k < 2) out.push({ n: `rtag${k}_${r}`, sel: sel(r, 5) + ' .t' + (k + 1), set: cells(r, o), origin: cardX(r, 5) }); } }
      for (const c of [0, 1, 2, 3]) out.push({ n: `card${c}`, sel: sel(0, c + 4), hide: '.card img,.card s,.card em', set: all(cells(0, {}), cls('noblack0')), origin: cardX(0, c + 4) });
      if (th === 'jazz') { out.slice(-4).forEach(l => { l.set = all(cells(0, {}), cls('noblack')); }); out.push({ n: 'black', sel: sel(0, 1), hide: '.card img,.card s,.card em', set: all(cells(0, {}), cls('onlyblack')), origin: cardX(0, 1) }); }
      return [...out, ...S.map(k => ({ n: `shade${k}`, w: 110, h: 10, m: 1, draw: e => { e.innerHTML = `<div class="spr on ${k ? 'back' : ''}" style="left:0;top:0;width:110px"><i style="top:0"></i></div>`; } })), Bake.plate('plate', th, NW), ...Bake.assist(th, AW), Bake.clock(th, T43 ? 152 : 100)];
    },
    fonts: th => Bake.fonts(th, NW, AW, T43 ? 152 : 100),
    geom(th) {
      const c = Bake.common(th), more = T43 ? 30 : 0, pc = l => l.map(([fx, ox, fy, oy]) => ({ fx, ox, fy, oy }));
      const oct = n => pc([[0, n, 0, 0], [1, 0, 0, 0], [1, 0, 1, -n], [1, -n, 1, 0], [0, 0, 1, 0], [0, 0, 0, n]]), rect = pc([[0, 0, 0, 0], [1, 0, 0, 0], [1, 0, 1, 0], [0, 0, 1, 0]]), circle = pc(Array.from({ length: 16 }, (_, i) => { const a = i * Math.PI / 8; return [.5 + .5 * Math.cos(a), 0, .5 + .5 * Math.sin(a), 0]; }));
      const edge = S.map(s => HALF[s].strips.map((t, i) => { const [a, b] = [EDGE[s][i], EDGE[s][i + 1]].sort((m, n) => m - n), L = i === 0 && !s, R = i === 0 && s; return [[TOP, L ? 0 : a + OFF, R ? 1280 : b + OFF], [FLOOR, L ? 0 : a - OFF, R ? 1280 : b - OFF]]; }));
      return { ...c, plate_w: NW, assist_w: AW, top: TOP, floor: FLOOR,
        cells: Bake.byId(n => { const r = Kit.MARVEL.includes(n) ? 0 : 1; return { reel: r, at: (r ? Kit.CAPCOM : Kit.MARVEL).indexOf(n) }; }), open_w: 80, reel_y: TY,
        // a card: its box, the face's box in it, the outline of the face's box (parts of its size, and units), where the face is held
        card: { y: S.map(r => (th === 'chrome' ? [10, 7] : th === 'panel' ? [3, 11] : [0, 5])[r]), h: { chrome: 37, panel: 44, jazz: 49 }[th] + more, inset: { chrome: [1.5, 0, 1.5, 0], panel: [2.5, 2.5, 2.5, 2.5], jazz: [1.75, 9, 1.75, 5] }[th], hold: th === 'jazz' ? .4 : .3 },
        card_clip: S.map(k => ({ chrome: oct(5), panel: k ? pc([[0, 1, 0, 2], [1, -3, 0, 0], [1, -1, 1, -2], [0, 4, 1, 0]]) : pc([[0, 4, 0, 0], [1, -1, 0, 2], [1, -4, 1, 0], [0, 1, 1, -2]]), jazz: rect }[th])),
        open: { x: th === 'jazz' ? 5 : 0, w: th === 'jazz' ? 70 : 80, y: S.map(r => ({ chrome: [4, -12], panel: [1, -9], jazz: [more, -16] }[th])[r]), h: { chrome: 62 + more, panel: 66 + more, jazz: 70 }[th], inset: Array(4).fill({ chrome: 4.5, panel: 5, jazz: 10.5 }[th]), hold: th === 'jazz' ? .4 : .3, turn: S.map(r => th === 'panel' ? r ? 2 : -2 : 0) },
        open_clip: { chrome: oct(7), panel: pc([[0, 4, 0, 0], [1, 0, 0, 3], [1, -4, 1, 0], [0, 0, 1, -2]]), jazz: circle }[th], blacks: th === 'jazz' ? 1 : 0, taken_multiply: th === 'panel' ? 1 : 0,
        strip: edge.map((e, s) => e.map((rows, i) => ({ rows, x: HALF[s].strips[i].d.offsetLeft, w: HALF[s].strips[i].w, face: HALF[s].strips[i].face, show: HALF[s].strips[i].show, number: HALF[s].strips[i].d.offsetLeft + parseFloat(HALF[s].strips[i].f.querySelector('b').style.left) }))), banner_alpha: [.46, 1],
        banner_zoom: Bake.byId(n => { const r = Kit.ROSTER[n]; return { z: S.map(s => T.map(i => { const t = HALF[s].strips[i], k = Math.max(t.show * 1.06 / r.face[2], H * (1 - t.face[1]) / (r.h - r.face[1]) * 1.02); return +(k * r.face[2] / t.w).toFixed(3); })) }; }),
        art: Bake.byId(n => ({ at: S.map(s => T.map(i => { const w = where(n, s, i); return [w.left, w.top, w.width, w.height]; })), foot: T.map(i => spot(n, i)) })),
        art_shadow: Bake.shadow({ chrome: [[0, 0, 1, '#080815'], [0, 0, 1, '#080815'], [0, 5, 9, '#080815b0']], panel: [[2, 0, 0, '#fcfcff'], [-2, 0, 0, '#fcfcff'], [0, 2, 0, '#fcfcff'], [0, -2, 0, '#fcfcff'], [5, 5, 0, '#080815']], jazz: [[0, 0, 1, '#041123'], [0, 6, 14, '#020812']] }[th]),
        foot_back: PLACE.back, foot: PLACE.done, foot_y: [SPR.now, SPR.done], spr_scale: [SPR.k / 2, SPR.k], back_dark: .62, shade_y: [394 - 399.84, 396 - 399.84].map((v, i) => T43 ? -6 : v),
        name_at: S.map(s => { const [x, y, w] = NAME(s, false); return [s ? 1280 - x - w : x, y, w]; }), name_up: S.map(s => { const [x, y, w] = NAME(s, true); return [s ? 1280 - x - w : x, y, w]; }), assist_at: S.map(s => { const [x, y, w] = PLATE[s]; return [s ? 1280 - x - w : x, y, w]; }),
        banner_name: S.map(s => T.map(i => { const [a, b] = T43 ? [EDGE[0][i], EDGE[0][i + 1]] : [EDGE[s][i], EDGE[s][i + 1]], k = (s && T43 ? -1 : 1) * (MID - 79 - (T43 ? 30 : 0)) * LEAN; return MINI(s, i, ((i ? a + k : a) + b + k) / 2); })), clock_at: [T43 ? 564 : 590, T43 ? 404 : 310, T43 ? 152 : 100],
      };
    },
    draw(D, g, st) {
      const end = s => st.side[s].phase === 'done', mx = (s, x) => s ? 1280 - x : x, c2 = st.theme === 'chrome' ? 'saturate(.7) brightness(.85)' : st.theme === 'jazz' ? 'saturate(.65) sepia(.25)' : '';
      for (const s of S) T.forEach(i => D.within({ clip: D.shape(g.strip[s][i].rows) }, () => D.layer(end(s) ? 'strips_done' : i === st.side[s].slot ? 'strips_now' : 'strips')));
      for (const s of S) { const p = st.side[s]; T.forEach(i => { const m = p.team[i], b = g.strip[s][i]; if (m) D.banner(m, s, { x: b.x, y: g.top, w: b.w, h: g.floor - g.top }, b.rows, b.face, g.banner_zoom[D.id(m.name)].z[s][i], g.banner_alpha[+end(s)], end(s) ? '' : c2); else D.layer(`num${i}_${+(i === p.slot)}`, b.number - 100, g.top); }); if (end(s)) D.layer(`foot${s}`); }
      D.layer('lines'); if (!end(0) || !end(1)) D.layer('words'); D.clock(...g.clock_at);
      for (const s of S) if (!end(s)) { const p = st.side[s], [x, y, w, h] = g.art[D.id(p.cur)].at[s][p.slot]; D.art(p, s, { x, y, w, h }, g.art_shadow); }
      for (const s of S) { const p = st.side[s]; if (end(s)) T.forEach(i => D.name('plate', D.label(p.team[i].name), s, ...g.banner_name[s][i])); else { D.name('plate', D.label(p.cur), s, ...(p.phase === 'assist' ? g.name_up : g.name_at)[s]); if (p.phase === 'assist') D.assist(p, ...g.assist_at[s]); } }
      for (const r of S) { D.layer(`rail${r}`, 0, g.reel_y[r]); const row = []; D.each(g.cells, (c, n) => { if (c.reel === r) row[c.at] = n; }); const open = row.filter(n => D.curOf(n).length).length, w = (1280 - open * g.open_w) / (28 - open), late = []; let x = 0;
        const face = (n, i, px, py, bw, bh, q, clip, how) => { const [l, t, rr, b] = q.inset, W = bw - l - rr, H = bh - t - b, k = Math.max(W / 160, H / 141), X = px + l, Y = py + t; D.face(n, i < 14 ? 0 : 1, [X + (W - 160 * k) * .5, Y + (H - 141 * k) * q.hold, 160 * k, 141 * k], clip.map(v => [X + v.fx * W + v.ox, Y + v.fy * H + v.oy]), 1, how); };
        row.forEach((n, i) => { const cur = D.curOf(n), who = D.takenBy(n); const px = x, y = g.reel_y[r]; x += cur.length ? g.open_w : w;
          if (cur.length) return late.push(() => { const o = g.open; D.layer(`open${cur.length > 1 ? 2 : cur[0]}_${r}`, px, y); D.within({ x: px + o.x + o.w / 2, y: y + o.y[r] + o.h / 2, rot: o.turn[r] }, () => face(n, i, -o.w / 2, -o.h / 2, o.w, o.h, o, g.open_clip, 'none')); cur.forEach(s => D.layer(`rtag${s}_${r}`, px, y)); });
          const z = w * 28 / 1280, got = who.length ? `got${who.length > 1 ? 2 : who[0]}_${r}` : '', how = !who.length ? 'none' : { chrome: 'brightness(.62) saturate(.25)', panel: 'grayscale(1) contrast(1.1) brightness(1.35)', jazz: 'brightness(.5) sepia(.5)' }[st.theme], multiply = f => { const c = D.ctx(); c.save(); c.globalCompositeOperation = 'multiply'; f(); c.restore(); };
          D.layer(`card${i % 4}`, px, y + g.card.y[r] - g.card.y[0], z, 1); if (who.length && st.theme === 'jazz') D.within({ clip: [[px, y], [px + w, y], [px + w, y + g.card.h + 5], [px, y + g.card.h + 5]] }, () => { const c = D.ctx(); c.globalAlpha = .62; D.poly([[px + .75, y + g.card.y[r]], [px + w - .75, y + g.card.y[r]], [px + w - .75, y + g.card.y[r] + g.card.h], [px + .75, y + g.card.y[r] + g.card.h]], '#6d6450'); });
          face(n, i, px, y + g.card.y[r], w, g.card.h, g.card, g.card_clip[i % 2], how); if (got) (g.taken_multiply ? multiply : f => f())(() => D.layer(got, px, y, z, 1)); if (g.blacks && [1, 2, 4, 5, 6].includes(i % 7)) late.unshift(() => D.layer('black', px, y + g.card.y[r])); });
        late.forEach(f => f()); }
      for (const s of S) { const p = st.side[s]; T.forEach(i => { const m = p.team[i], who = m ?? (i === p.slot ? p : null); if (!who) return; const back = !!m && !end(s), x = end(s) ? g.foot[s][i] : mx(s, back ? g.foot_back[i] : g.art[D.id(p.cur)].foot[i]), y = g.foot_y[+end(s)]; D.layer(`shade${+back}`, x - 55, y + g.shade_y[+back]); D.sprite(who, s, x, y, g.spr_scale[+!back], end(s), [], back ? `brightness(${g.back_dark}) saturate(.75)` : ''); }); }
    },
  };
}
