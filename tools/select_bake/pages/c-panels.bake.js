/* The Spread's layers and numbers. */
{
  const S = [0, 1], T = [0, 1, 2], PW = T43 ? 610 : 360, slots = () => [...document.querySelectorAll('.slot')];
  const state = st => on => slots().forEach(e => { if (on) { e._was = [e.style.clipPath, e.dataset.st]; e.style.clipPath = 'none'; e.dataset.st = st; } else [e.style.clipPath, e.dataset.st] = e._was; });
  const css = document.createElement('style'); css.textContent = '#stage.k1only .k0 .lit{visibility:hidden!important}'; document.head.append(css);
  const hot = s => ({ el: cellOf[[Kit.MARVEL, Kit.CAPCOM][s][8]], n: [Kit.MARVEL, Kit.CAPCOM][s][8] });
  Bake.page = {
    layers(th) {
      const ink = th === 'jazz' ? '#041123' : '#080815', g = (n, st, k, w) => ({ n, sel: S.map(s => `.s${s} .${k} .${w}`).join(), set: state(st), solid: true, under: ink, rows: [0, H] });
      const out = [{ n: 'back', sel: '#back', solid: true, under: ink }, g('ground', 'open', 'k0', 'ground'), g('ground_dim', 'wait', 'k0', 'ground'), g('lit', 'full', 'k0', 'lit'), ...(th === 'panel' ? [g('lit_mid', 'full', 'k1', 'lit')] : []),
        { n: 'front', sel: '#front' }, { n: 'title', sel: '#title' }, { n: 'cells', sel: '#cells', hide: '#cells img', set: on => { for (const c of $('cells').children) { if (on) { c._w = [c.dataset.cur, c.dataset.in]; c.dataset.cur = c.dataset.in = ''; } else [c.dataset.cur, c.dataset.in] = c._w; } } }];
      for (const i of T) out.push({ n: `num${i}`, w: 200, h: 200, m: 4, draw: e => { e.innerHTML = `<div class="num" style="left:0;top:0">${i + 1}</div>`; } });
      for (const s of S) {
        for (const i of T) out.push({ n: `bar${s}${i}`, sel: `.lay.s${s} > .bar:nth-child(${4 + i})`, origin: () => [400, 0], set: on => { const q = P[s].bar[i].style; if (on) { q._w = q.transform; P[s].bar[i]._w = q.transform; q.transform = q.transform.replace(/translateX\([^)]*\)/, 'translateX(400px)'); } else q.transform = P[s].bar[i]._w; } });
        out.push({ n: `hot${s}`, sel: `#cells [data-char="${hot(s).n}"]`, hide: '#cells img', origin: () => hot(s).el._at.slice(0, 2), set: on => { hot(s).el.dataset.cur = on ? '1' : ''; hot(s).el.dataset.in = ''; } });
        for (const m of S) out.push({ n: `cursor${s}${m}`, w: 52, h: 46 * CK, m: 14, draw: e => Bake.svg(e, `<g ${m ? 'transform="translate(51.2 0) scale(-1 1)"' : ''}><g transform="scale(1 ${CK})">${LOOK[th].cursor(s).replace(/<path/g, T43 ? '<path vector-effect="non-scaling-stroke"' : '<path')}</g></g>`) });
        out.push({ n: `tag${s}`, w: 1, h: 1, m: 22, draw: e => Bake.svg(e, LOOK[th].tag(s)) });
      }
      return [...out, { n: 'shade', w: 92, h: 15, m: 1, draw: e => { e.innerHTML = '<div class="fig" style="transform:translate(46px,7px)"><i></i></div>'; } }, Bake.plate('plate', th, PW), ...Bake.assist(th, PLATE[0]), Bake.clock(th, CLOCK)];
    },
    fonts: th => Bake.fonts(th, PW, PLATE[0], CLOCK),
    geom(th) {
      const c = Bake.common(th), ch = CH - 2, cover = [51.2, ch * 160 / 141], full = Math.max(51.2, ch * 160 / 141), ph = Math.max(ch, 51.2 * 141 / 160);
      return { ...c, plate_w: PW, assist_w: PLATE[0], slant: SL, floor: H, outside: OUT, dividers: T.concat(3).map(bounds),      // x of the four dividers at y 0, by the member being chosen (3: the team is complete); the first stays upright at the screen's edge
        cells: Bake.byId(n => ({ x: cellOf[n]._at[0], y: cellOf[n]._at[1], side: cellOf[n]._at[2] })), cell_clip: S.map(s => s ? [[9.2, 0], [51.2, 0], [44.2, ch], [2.2, ch]] : [[0, 0], [42, 0], [49, ch], [7, ch]]), cell_face: [(51.2 - full) / 2, (ch - ph) / 2, full, ph], cell_h: ch, taken_bar: 7, taken_dark: .42, over_dark: .5, tag: S.map(s => [s ? 50 : 0, -6]),
        number: { open: [[32, 46], [46, 46], [46, 46]], open_k: .42, wait_k: .8 }, big_num: 100,
        banner: { w: 300, h: T43 ? 760 : 680, y: -60, off: -15, pivot: 220, at: 145, k: [.7, 1], zoom: T43 ? .74 : .62, alpha: [.48, 1] }, banner_face: [.5, 220 / (T43 ? 760 : 680)],
        art: S.map(s => T.map(i => { const v = P[s].big[i].cv; return { x: parseFloat(v.style.left), y: 6, w: parseFloat(v.style.width), h: H - 12 }; })), art_grow: 130,
        foot_now: [[165, FLOOR], [190, FLOOR], [165, FLOOR]], foot_back: [[[58, BACK], [274, BACK]], [[62, BACK], [274, BACK]], [[58, BACK], [274, BACK]]], foot: ROW, spr_scale: [1, 1.5].map(v => v * (T43 ? 1.3 : 1)), back_dark: .55, shade_k: [.66, 1], shade_at: [-46, -7],
        name_at: S.map(s => T43 ? [s ? 660 : 10, 860, 610] : [s ? 912 : 8, 667, 360]), name_up: S.map(s => T43 ? [s ? 914 : 6, 838, 360] : [s ? 644 : 414, 673, 222]), banner_name: S.map(s => T.map(i => T43 ? [X(s, 6 + i * 169 + (s ? 296 : 0)), 844 + i * 39, 296] : [X(s, 6 + i * 209 + (s ? 206 : 0)), 675, 206])), assist_at: S.map(s => [X(s, 6) - (s ? PLATE[0] : 0), PLATE[1], PLATE[0]]), clock_at: [T43 ? 569 : 591, T43 ? 14 : 8, CLOCK],
      };
    },
    draw(D, g, st) {
      const mx = (s, x) => s ? 1280 - x : x, at = (b, y) => b === g.outside ? b : b + g.slant * y, mid = (l, r, y) => (Math.max(0, at(l, y)) + at(r, y)) / 2;
      const clip = (s, l, r, w = 0) => [[at(l, 0) - w, 0], [at(r, 0) + w, 0], [at(r, g.floor) + w, g.floor], [at(l, g.floor) - w, g.floor]].map(([x, y]) => [mx(s, x), y]);
      const over = st.side.every(p => p.phase === 'done');
      D.layer('back');
      for (const s of S) { const p = st.side[s], end = p.phase === 'done', b = g.dividers[end ? 3 : p.slot];
        T.forEach(i => { const m = p.team[i], open = !end && i === p.slot, l = b[i], r = b[i + 1]; D.within({ clip: clip(s, l, r) }, () => {
          D.layer(end ? i === 1 && st.theme === 'panel' ? 'lit_mid' : 'lit' : open ? 'ground' : 'ground_dim');
          if (!m) { const k = open ? g.number.open_k : g.number.wait_k, x = open ? mx(s, Math.max(0, at(l, 0)) + g.number.open[i][0]) : mx(s, mid(l, r, g.floor / 2)), y = open ? g.number.open[i][1] : g.floor / 2; D.layer(`num${i}`, x - g.big_num * k, y - g.big_num * k, k); }
          else { const n = g.banner, k = n.k[+end], x = mx(s, mid(l, r, n.at)); D.banner(m, s, { x: x - n.w / 2 * k, y: n.y + n.off + n.pivot * (1 - k), w: n.w * k, h: n.h * k }, null, g.banner_face, n.zoom, n.alpha[+end]); } }); });
        T.forEach(i => D.layer(`bar${s}${i}`, mx(s, b[i + 1]), 0)); }
      D.layer('front'); D.layer('cells');
      D.each(g.cells, (c, n) => { const who = D.takenBy(n), q = g.cell_clip[c.side].map(([x, y]) => [x + c.x, y + c.y]), f = g.cell_face, left = q[3][0], right = q[2][0];
        if (D.curOf(n).length) D.layer(`hot${c.side}`, c.x, c.y);
        D.face(n, c.side, [c.x + f[0], c.y + f[1], f[2], f[3]], q, 1, over ? `brightness(${g.over_dark}) saturate(.7)` : who.length ? `grayscale(.85) brightness(${g.taken_dark})` : 'none');
        who.forEach((s, k) => D.within({ clip: q }, () => { const x0 = who.length > 1 && k ? c.x + 25.6 : c.x, x1 = who.length > 1 && !k ? c.x + 25.6 : c.x + 52, y1 = c.y + g.cell_h; D.poly([[x0, y1 - g.taken_bar], [x1, y1 - g.taken_bar], [x1, y1], [x0, y1]], g.player[s]); })); });
      const figs = front => { for (const s of S) { const p = st.side[s], end = p.phase === 'done'; const fig = i => { const m = p.team[i], who = m ?? (i === p.slot ? p : null); if (!who) return; const back = !end && !!m; if (back === front) return; const [x, y] = end ? g.foot[i] : m ? g.foot_back[p.slot][i] : g.foot_now[p.slot], k = g.shade_k[+!back]; D.layer('shade', mx(s, x) + g.shade_at[0] * k, y + .5 + (g.shade_at[1] - .5) * k, k); D.sprite(who, s, mx(s, x), y, g.spr_scale[+!back], end, [], back ? `brightness(${g.back_dark}) saturate(.8)` : ''); };
        (end ? [0, 2, 1] : T).forEach(fig); } };
      figs(false);
      for (const s of S) { const p = st.side[s], b = g.dividers[p.slot]; if (p.phase !== 'done') D.within({ clip: clip(s, b[p.slot], b[p.slot + 1], g.art_grow) }, () => D.art(p, s, g.art[s][p.slot], [])); }
      D.layer('title'); D.clock(...g.clock_at);
      const same = !over && st.side[0].cur === st.side[1].cur && st.side.every(p => p.phase !== 'done');
      for (const s of S) { const p = st.side[s], c = g.cells[D.id(p.cur)]; if (p.phase === 'done') T.forEach(i => D.name('plate', D.label(p.team[i].name), s, ...g.banner_name[s][i])); else { D.name('plate', D.label(p.cur), s, ...(p.phase === 'assist' ? g.name_up : g.name_at)[s]); if (p.phase === 'assist') D.assist(p, ...g.assist_at[s]);
          const w = 62, h = g.cell_h + 12, bx = c.x - 5, by = c.y - 6, cut = s ? [[bx + 1.1 * w, by - .4 * h], [bx + 1.3 * w, by + 1.4 * h], [bx - .3 * w, by + 1.4 * h]] : [[bx - .3 * w, by - .4 * h], [bx + 1.1 * w, by - .4 * h], [bx - .3 * w, by + 1.4 * h]];
          D.within({ clip: same ? cut : undefined }, () => D.layer(`cursor${s}${c.side}`, c.x, c.y)); D.layer(`tag${s}`, c.x + g.tag[s][0], c.y + g.tag[s][1]); } }
      figs(true);
    },
  };
}
