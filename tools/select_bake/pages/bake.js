/* What the bake (bake.cjs) and the checker add to a page: which parts of it to capture, and the numbers a drawer needs.
   Every page has a file of its own, <page>.bake.js, that fills Bake.page = { layers( theme ), fonts( theme ), geom( theme ),
   draw( D, g, state ) }; this one holds what they share. A layer is
     { n: name, sel: what of the page to show, hide: what of that to leave out, solid: no alpha }     on the stage's own place
     (rows: only these rows [y0, y1]; crop: only this box [x0, y0, x1, y1]; origin: the place its numbers start from; set( on ): puts the page in the state, and back)
     { n: name, w, h, m: margin, draw: el => ... }     a part, drawn on a bench; its origin is el's upper left corner */
const Bake = (() => {
  const stage = document.getElementById('stage'), css = document.createElement('style'); css.textContent = `
    html,body.bare,.bare #view,.bare #stage{background:transparent!important} .bare #stage{overflow:visible!important}
    #stage.only *{visibility:hidden!important} #stage.only .show,#stage.only .show *{visibility:visible!important} #stage.only .hide,#stage.only .hide *{visibility:hidden!important}
    #stage.only :is(clipPath,pattern,clipPath *,pattern *){visibility:visible!important}
    #bench,#bench *{transition:none!important;animation:none!important} #bench>div{position:absolute}`; document.head.append(css);
  const tall = !!Kit.tall, bench = document.createElement('div'); bench.id = 'bench'; bench.style.cssText = 'position:absolute;left:0;top:0;z-index:99'; stage.append(bench);
  const id = {}, names = Object.keys(Kit.ROSTER); for (const n of names) id[parseInt(Kit.ROSTER[n].id, 16)] = n;
  const byId = f => Array.from({ length: 59 }, (_, i) => id[i] ? f(id[i], i) : null);
  // the still cells' boxes: [character, middle x, middle y, width], with no cursor on them
  function places() { stage.querySelectorAll('[data-char]').forEach(c => { c.dataset.cur = c.dataset.in = ''; }); page_.page.rest?.(); return [...stage.querySelectorAll('[data-char]')].map(c => { const b = c.getBoundingClientRect(); return [parseInt(Kit.ROSTER[c.dataset.char].id, 16), +(b.x + b.width / 2).toFixed(2), +(b.y + b.height / 2).toFixed(2), +b.width.toFixed(2)]; }); }
  // shows only one layer of the page; null puts the page back
  function only(l) {
    stage.querySelectorAll('.show,.hide').forEach(e => e.classList.remove('show', 'hide')); stage.classList.toggle('only', !!l); document.body.classList.toggle('bare', !!l); bench.innerHTML = '';
    if (!l || !l.sel) return; stage.querySelectorAll(l.sel).forEach(e => e.classList.add('show')); if (l.hide) stage.querySelectorAll(l.hide).forEach(e => e.classList.add('hide'));
  }
  // puts parts on the bench at places [x, y] of whole texels
  function lay(list, at) { only({}); list.forEach((l, i) => { const e = document.createElement('div'); e.style.cssText = `left:${at[i][0]}px;top:${at[i][1]}px;width:${l.w}px;height:${l.h}px`; bench.append(e); e.className = 'show'; l.draw(e); e.querySelectorAll('*').forEach(c => c.classList.add('show')); }); }
  const svg = (e, body, w = 10, h = 10) => { e.innerHTML = `<svg width="${w}" height="${h}" style="position:absolute;left:0;top:0;overflow:visible">${body}</svg>`; };
  const keep = (e, f) => { e.querySelectorAll('svg > :not(defs)').forEach((c, i) => { if (!f(c, i)) c.remove(); }); };

  // ---- the plates and the clock, which all four screens share
  const FAMILY = { chrome: 'Arial', panel: 'Impact', jazz: 'Georgia' }, NUM = { chrome: 'Impact', panel: 'Impact', jazz: 'Georgia' };
  const plate = (n, th, w) => ({ n, w, h: w / 8, m: 14, draw: e => Themes.nameplate(e, th, '', 0, w) });
  const step = 153;
  function assist(th, w) {
    const k = w / 480, body = th === 'panel' ? 2 : 1, cell = (n, i) => ({ n, w: 178 * k, h: 72 * k, m: 6, draw: e => { Themes.assist(e, th, 'ryu', 1, 0, w); const all = [...e.querySelectorAll('svg > :not(defs)')].slice(body), dots = all.filter(c => c.tagName === 'circle'), end = all.indexOf(dots[i]); let from = end; while (from && all[from - 1].tagName === 'path') from--; e.querySelectorAll('svg > :not(defs)').forEach(c => { if (!all.slice(from, end).includes(c)) c.remove(); }); e.firstChild.style.marginLeft = -i * step * k + 'px'; } });
    const dot = (n, a) => ({ n, w: 34 * k, h: 34 * k, m: 0, draw: e => svg(e, `<circle cx="${17 * k}" cy="${17 * k}" r="${14 * k}" ${a}/>`) });
    return [{ n: 'assist', w, h: 72 * k, m: 8, draw: e => { Themes.assist(e, th, 'ryu', 1, 0, w); keep(e, (c, i) => i < body); } }, cell('assist_cell', 0), cell('assist_on', 1), dot('assist_dot', 'fill="#fff"'), dot('assist_ring', `fill="none" stroke="${th === 'jazz' ? '#ffd680' : '#fcfcff'}" stroke-width="${1.5 * k}"`)];
  }
  const clock = (th, size) => ({ n: 'clock', w: size, h: size, m: 26, draw: e => Themes.timer(e, th, '', size) });
  const ASCII = Array.from({ length: 95 }, (_, i) => String.fromCharCode(32 + i)).join('');
  // a font: glyphs in white, the letter and (when edge is not 0) the letter with its outline; colour: the pictures of the clock's digits
  const font = (n, family, weight, size, edge, chars = ASCII, o = {}) => ({ n, family, weight, size, edge, chars, italic: o.italic ?? true, ...o });
  const fonts = (th, nameW, assistW, clockSize) => [
    font('name', FAMILY[th], th === 'panel' ? 400 : 900, (th === 'panel' ? 20 : 21) * nameW / 320, (th === 'jazz' ? 1 : th === 'panel' ? 0 : 2.5) * nameW / 320),
    font('assist', th === 'jazz' ? 'Georgia' : 'Arial', 900, 17 * assistW / 480, 1.5 * assistW / 480),
    font('sign', 'Arial', 900, 20 * assistW / 480, 2.5 * assistW / 480, '\u03b1\u03b2\u03b3'),
    font('clock', NUM[th], th === 'jazz' ? 900 : 400, { chrome: 29, panel: 37 * .86, jazz: 25 }[th] * clockSize / 72, 0, '0123456789\u221e', { colour: true, k: clockSize / 72, th }),
  ];
  const ctx = document.createElement('canvas').getContext('2d'), css1 = (f, size = f.size) => `${f.italic ? 'italic ' : ''}${f.weight} ${size}px "${f.family}"`;
  const width = (f, t, size = f.size) => { if (f.colour && t === '\u221e') return 35 * f.k; ctx.font = css1(f, size); return ctx.measureText(t).width; };
  // the sign of a clock that does not run, drawn: the fonts' own is small and thin beside their digits
  function endless(f) {
    const p = 'M0 0C4.5 -6 8 -8.6 11.5 -8.6A8.6 8.6 0 0 1 11.5 8.6C8 8.6 4.5 6 0 0C-4.5 -6 -8 -8.6 -11.5 -8.6A8.6 8.6 0 0 0 -11.5 8.6C-8 8.6 -4.5 6 0 0Z', line = (dx, dy, c, w) => `<path d="${p}" transform="translate(${dx} ${dy})" fill="none" stroke="${c}" stroke-width="${w}" stroke-linejoin="round"/>`;
    const [y, turn, body] = { chrome: [11, -14, line(0, 0, '#080815', 8) + line(0, 0, '#fcfcff', 5.6)], panel: [11.2, -14, line(1.6, 1.9, '#080815', 9.6) + line(1.6, 1.9, '#ff4334', 5.6) + line(0, 0, '#080815', 8.4) + line(0, 0, '#fcfcff', 5.4)], jazz: [8.5, -10, line(0, 0, '#080815', 6) + line(0, 0, '#fff5cb', 3.8)] }[f.th];
    return { w: 2, h: 2, m: 0, draw: e => svg(e, `<g transform="scale(${f.k}) translate(17.5 ${-y}) skewX(${turn}) scale(.82)">${body}</g>`) };
  }
  function glyph(f, c, edge) {    // a part whose origin is the pen on the line
    if (f.colour && c === '\u221e') return endless(f);
    const t = c.replace('&', '&amp;').replace('<', '&lt;'), at = `font-family="${f.family}" font-weight="${f.weight}" font-style="${f.italic ? 'italic' : 'normal'}" font-size="${f.size}" xml:space="preserve"`, k = f.k, dig = (x, y, fill, ink, sw) => `<text x="${x * k}" y="${y * k}" ${at} fill="${fill}" stroke="${ink}" stroke-width="${sw * k}" paint-order="stroke" stroke-linejoin="round">${t}</text>`;
    const body = f.colour ? { chrome: () => dig(0, 0, '#fcfcff', '#080815', 2), panel: () => dig(1.3, 1.7, '#ff4334', '#080815', 4.3) + dig(0, 0, '#fcfcff', '#080815', 2.6), jazz: () => dig(0, 0, '#fff5cb', '#080815', 1) }[f.th]() : `<text ${at} fill="#fff" ${edge ? `stroke="#fff" stroke-width="${f.edge}" stroke-linejoin="round"` : ''}>${t}</text>`;
    return { w: 2, h: 2, m: 0, draw: e => svg(e, body) };
  }
  // the numbers of the plates, in their own units: a name plate is 320 x 40, the assists' 480 x 72, the clock 72 x 72 round its middle
  const common = th => { const sk = th === 'panel' ? 6 : th === 'chrome' ? 4 : 0, ink = '#080815'; return {
    name: { x: 26, y: th === 'panel' ? 27.3 : 27.5, size: th === 'panel' ? 20 : 21, max: 214, fill: th === 'jazz' ? '#fff4d9' : '#fcfcff', edge: th === 'panel' ? '#00000000' : ink },
    assist: { cell: 12, step, dot: [3 + sk, 18], sign: [20 + sk, 41, 20], text_x: 40 + sk, text_y: [41, 31, 48], size: [17, 15], max: 102, fill: [th === 'jazz' ? '#fff4d9' : '#fcfcff', th === 'jazz' ? '#fff4d9' : th === 'panel' ? ink : '#fcfcff'], edge: [ink, th === 'panel' ? '#00000000' : ink] },
    clock: { y: th === 'chrome' ? 11 : th === 'panel' ? 13 * .86 : 8.5, size: { chrome: 29, panel: 37 * .86, jazz: 25 }[th], ticks: th === 'chrome' ? 30 : 0, tick_r: 26, tick_len: 2.6, tick_w: 1.4, tick: '#4eeeff' },
    player: { chrome: ['#46a2ff', '#ff4662'], panel: ['#46a2ff', '#ff4662'], jazz: ['#5fc4c0', '#e0705c'] }[th], ink: th === 'jazz' ? '#041123' : ink,
  }; };
  // drop shadows of a painting or a sprite, first drawn first: [x, y, blur, colour]
  const shadow = l => l.map(([x, y, blur, c]) => ({ x, y, blur, c }));
  // rows of a shape between two lines that go down: [y, left, right]
  function rows(l, r, y0, y1) {
    const at = (p, y) => { let i = 1; while (i < p.length - 1 && p[i][1] < y) i++; const [a, b] = [p[i - 1], p[i]]; return b[1] === a[1] ? b[0] : a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]); };
    const ys = [...new Set([y0, ...l.map(p => p[1]), ...r.map(p => p[1]), y1].filter(y => y >= y0 && y <= y1).map(y => +y.toFixed(3)))].sort((a, b) => a - b);
    return ys.map(y => [y, at(l, y), at(r, y)]);
  }
  const page_ = { places, tall, only, lay, svg, keep, plate, assist, clock, font, fonts, glyph, width, common, shadow, rows, byId, id, FAMILY, NUM, page: null };
  return page_;
})();
