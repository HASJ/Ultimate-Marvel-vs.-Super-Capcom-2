/* The three lifebar themes' elements for the select screen, drawn from the game's own HUD art (ports/port/nl/fight_hud.svg)
   and put on the page as CSS variables under #stage[data-theme] plus a few SVG makers. Load after kit.js.

   Themes.timer(el, theme, seconds, size)              the HUD's clock
   Themes.nameplate(el, theme, text, side, width)      a name on the life bar's frame, mirrored for side 1 (height = width * .125)
   Themes.assist(el, theme, character, chosen, side, width)  the three assists: symbol and move name (height = width * .15)
   All replace el's content.  Themes.star(points) -> path data of the four-point glint, radius 1, centre 0 0. */
const Themes = (() => {
  const css = document.createElement('style'); css.textContent = `
  #stage[data-theme=chrome]{--ink:#080815;--deep:#0a1027;--panel:#1c2440;--line:#889ad4;--accent:#4eeeff;--accent2:#9572d8;--text:#fcfcff;--p1:#46a2ff;--p2:#ff4662;
    --metal:linear-gradient(#fff,#cef5ff 17%,#8ba5ca 33%,#44568a 50%,#16224c 67%,#4a6c95 83%,#d6f3ff);--fill:linear-gradient(90deg,#ffb50a,#ffd73c 50%,#fff887);
    --font:italic 900 1em/1 "Arial Black",Arial,sans-serif;--num:400 1em/1 Impact,sans-serif}
  #stage[data-theme=panel]{--ink:#080815;--deep:#172039;--panel:#21152f;--line:#fcfcff;--accent:#ffed38;--accent2:#ff4334;--text:#fcfcff;--p1:#46a2ff;--p2:#ff4662;
    --metal:linear-gradient(#fcfcff,#fcfcff);--fill:linear-gradient(90deg,#ffb511,#fffa79);
    --dots:radial-gradient(circle at 1.6px 1.6px,#0a081240 1.3px,transparent 1.6px) 0 0/5.5px 5.5px;
    --font:italic 400 1.12em/1 Impact,"Arial Black",sans-serif;--num:400 1em/1 Impact,sans-serif}
  #stage[data-theme=jazz]{--ink:#041123;--deep:#071524;--panel:#101931;--line:#c18a46;--accent:#ffd680;--accent2:#00a29d;--text:#fff4d9;--p1:#5fc4c0;--p2:#e0705c;
    --metal:linear-gradient(#fff8cf,#ffb84e 25%,#fdec97 50%,#a4601f 75%,#f8d68a);--fill:linear-gradient(90deg,#00a29d,#caffcf);
    --font:italic 700 1em/1 Georgia,serif;--num:italic 900 1em/1 Georgia,serif}`; document.head.append(css);
  const star = 'M0 -1Q.03 -.06 1 0Q.03 .06 0 1Q-.03 .06 -1 0Q-.03 -.06 0 -1';
  const burst = 'M-21 -20L-15 -20 -13 -31 -3 -24 14 -34 13 -23 33 -27 26 -16 30.5 -9 27 -4 30.5 1 28 5 41 10 28 13 34 22 17 20 14 32 4 24 -10 35 -12 23 -32 28 -26 15 -42 9 -28 4 -30.5 -1 -27 -6 -30.5 -12 -26 -16 -33 -24Z';
  let n = 0;
  const defs = id => `<defs><linearGradient id="st${id}" x2="0" y2="1"><stop offset="0" stop-color="#fff"/><stop offset=".17" stop-color="#cef5ff"/><stop offset=".33" stop-color="#8ba5ca"/><stop offset=".5" stop-color="#44568a"/><stop offset=".67" stop-color="#16224c"/><stop offset=".83" stop-color="#4a6c95"/><stop offset="1" stop-color="#d6f3ff"/></linearGradient>
    <linearGradient id="in${id}" x2="0" y2="1"><stop offset="0" stop-color="#1c2440"/><stop offset=".5" stop-color="#0a1027"/><stop offset="1" stop-color="#131328"/></linearGradient>
    <pattern id="do${id}" width="3.5" height="3.5" patternUnits="userSpaceOnUse" patternTransform="rotate(30)"><circle cx="1" cy="1" r=".8" fill="#0a0812" opacity=".24"/></pattern></defs>`;
  const text = (t, x, y, size, o = {}) => `<text x="${x}" y="${y}" text-anchor="${o.at ?? 'middle'}" fill="${o.fill ?? '#fcfcff'}" font-family="${o.font ?? 'Arial'}" font-weight="${o.weight ?? 900}" font-style="${o.italic === false ? 'normal' : 'italic'}" font-size="${size}" ${o.fit ? `textLength="${o.fit}" lengthAdjust="spacingAndGlyphs"` : ''} stroke="${o.edge ?? '#080815'}" stroke-width="${o.sw ?? 2}" paint-order="stroke" stroke-linejoin="round">${String(t).replace(/&/g, '&amp;')}</text>`;
  const svg = (el, w, h, vb, body) => { const id = ++n; el.innerHTML = `<svg width="${w}" height="${h}" viewBox="${vb}" style="display:block;overflow:visible">${defs(id)}${body(id)}</svg>`; };
  const ctx = document.createElement('canvas').getContext('2d');
  const wide = (t, size, font) => { ctx.font = `italic 900 ${size}px ${font}`; return ctx.measureText(t).width; };
  const fit = (t, size, font, max) => { const w = wide(t, size, font); return w > max ? max : null; };

  function timer(el, th, sec, size = 90) {
    const ticks = (k, from, len, w, fill) => Array.from({ length: k }, (_, i) => `<rect x="${-w / 2}" y="${from}" width="${w}" height="${i % 5 ? len : len * 1.7}" fill="${typeof fill === 'function' ? fill(i / k) : fill}" transform="rotate(${i * 360 / k})"/>`).join('');
    svg(el, size, size, '-36 -36 72 72', id => th === 'chrome'
      ? `<circle r="32" fill="url(#st${id})" stroke="#080815" stroke-width="2"/><circle r="27.5" fill="url(#in${id})" stroke="#fcfcff" stroke-width=".9"/>${ticks(30, -26, 2.6, 1.4, f => f < sec / 99 ? '#4eeeff' : '#636586')}${text(sec, 0, 11, 29, { font: 'Impact', weight: 400 })}<path d="${star}" transform="translate(22 -23) scale(7)" fill="#fcfcff"/>`
      : th === 'panel'
        ? `<g transform="scale(.86)"><path d="${burst}" fill="#ffed38" stroke="#080815" stroke-width="3"/><path d="${burst}" fill="url(#do${id})"/>${text(sec, 1.5, 15, 37, { font: 'Impact', weight: 400, fill: '#ff4334', sw: 5 })}${text(sec, 0, 13, 37, { font: 'Impact', weight: 400, sw: 3 })}</g>`
        : `<path d="M-46 9H46M-42 12.5H42M-38 16H38" stroke="#ffd680"/><circle r="32" fill="#080815" stroke="#ffd680" stroke-width="1.6"/>${[29.6, 28, 26.4, 24.8, 23.2].map(r => `<circle r="${r}" fill="none" stroke="#444255" stroke-width=".7"/>`).join('')}<circle r="21.5" fill="none" stroke="#ffd680" stroke-width=".7"/>${ticks(40, -30, 2.4, 1, '#fdd885')}${text(sec, 0, 8.5, 25, { font: 'Georgia', fill: '#fff5cb', sw: 1 })}`);
  }
  function nameplate(el, th, name, side, w = 360) {
    const W = 320, H = 40, t = String(name).toUpperCase(), font = th === 'jazz' ? 'Georgia' : th === 'panel' ? 'Impact' : 'Arial', size = th === 'panel' ? 20 : 21, f = fit(t, size, font, 214);
    const x = side ? W - 26 : 26, at = side ? 'end' : 'start', m = side ? `transform="translate(${W} 0) scale(-1 1)"` : '';
    svg(el, w, w * H / W, `0 0 ${W} ${H}`, id => (th === 'chrome'
      ? `<g ${m}><path d="M6 3H296L314 20 296 37H16L4 26Z" fill="url(#st${id})" stroke="#080815" stroke-width="2"/><path d="M12 7H294L308 20 294 33H18L10 25Z" fill="url(#in${id})" stroke="#080815"/>${['#6549b6', '#9572d8', '#c499ff', '#fff'].map((c, i) => `<path d="M${266 + i * 8} 10l-14 20h5l14-20Z" fill="${c}"/>`).join('')}<path d="${star}" transform="translate(296 5) scale(9)" fill="#fcfcff"/></g>`
      : th === 'panel'
        ? `<g ${m}><path d="M2 7L318 1 300 36 4 41Z" fill="#080815"/><path d="M7 8L310 4 296 32 8 36Z" fill="#fcfcff"/><path d="M12 11L302 8 292 28 13 32Z" fill="#172039"/><path d="M262 9l-10 20h7l10-20ZM276 9l-10 20h7l10-20ZM290 8l-10 20h7l10-20Z" fill="#fff"/></g>`
        : `<g ${m}><path d="M290 12H304A9 9 0 0 1 304 28H290ZM286 7H298A13 13 0 0 1 298 33H286Z" fill="#041123" stroke="#ffd680"/><path d="M4 3H284A17 17 0 0 1 284 37H4Z" fill="#071524" stroke="#ffd680" stroke-width="1.6"/><path d="M8 7H284A13 13 0 0 1 284 33H8Z" fill="none" stroke="#c18a46" stroke-width=".9"/>${[0, 1, 2, 3].map(i => `<path d="M${252 + i * 9} 20l3-3 3 3-3 3Z" fill="#ffd680"/>`).join('')}</g>`)
      + text(t, x, th === 'panel' ? 27.3 : 27.5, size, { font, at, fit: f, weight: th === 'panel' ? 400 : 900, fill: th === 'jazz' ? '#fff4d9' : '#fcfcff', sw: th === 'jazz' ? 1 : th === 'panel' ? 0 : 2.5 }));
  }
  const TYPE = { Projectile: '#ff7800', Ground: '#be781e', Expansion: '#a046eb', Dash: '#00bea0', 'Anti-air': '#28a0ff', Variety: '#eb32aa', Throw: '#503cd2', 'Air Throw': '#6e64ff', Heal: '#3cc83c', Enhance: '#fac800', Capture: '#dc1e5a', Launcher: '#e61e1e', Balance: '#828ca5' };
  function assist(el, th, name, chosen, side, w = 420) {
    const W = 480, H = 72, list = Kit.ROSTER[name].assists, font = th === 'jazz' ? 'Georgia' : 'Arial', cw = 150, sk = th === 'panel' ? 12 : th === 'chrome' ? 8 : 0, col = ['#ff60de', '#6cff5f', '#35d6ff'];
    const wrap = t => { if (t.length < 14) return [t]; const p = t.split(' '); let best = [t], v = 1e9; for (let i = 1; i < p.length; i++) { const a = p.slice(0, i).join(' '), b = p.slice(i).join(' '), m = Math.max(a.length, b.length); if (m < v) { v = m; best = [a, b]; } } return best; };
    svg(el, w, w * H / W, `0 0 ${W} ${H}`, id => {
      const cell = i => { const x = 12 + i * (cw + 3); return th === 'jazz' ? `M${x + 8} 8H${x + cw - 8}A8 8 0 0 1 ${x + cw} 16V54A8 8 0 0 1 ${x + cw - 8} 62H${x + 8}A8 8 0 0 1 ${x} 54V16A8 8 0 0 1 ${x + 8} 8Z` : `M${x + sk} 8H${x + cw + sk - 3}L${x + cw - 3} 62H${x}Z`; };
      const body = th === 'chrome' ? `<path d="M14 0H${W - 8}L${W} 10 ${W - 8} 70H8L0 60Z" fill="url(#st${id})" stroke="#080815" stroke-width="2"/>` : th === 'panel' ? `<path d="M10 2L${W} -3 ${W - 10} 73 0 76Z" fill="#080815"/><path d="M14 3L${W - 4} 1 ${W - 12} 69 5 71Z" fill="#fcfcff"/>` : `<rect x="3" y="1" width="${W - 6}" height="68" rx="14" fill="#041123" stroke="#ffd680" stroke-width="1.6"/>`;
      return body + list.map(([move, type], i) => {
        const on = i === chosen, x = 12 + i * (cw + 3) + sk / 2, lines = wrap(move), big = lines.length > 1 ? 15 : 17;
        const face = th === 'panel' ? (on ? '#ffed38' : '#172039') : th === 'chrome' ? (on ? '#2a4a8c' : `url(#in${id})`) : (on ? '#0b5c62' : '#071524');
        const ink = th === 'panel' && on ? '#080815' : th === 'jazz' ? '#fff4d9' : '#fcfcff';
        return `<path d="${cell(i)}" fill="${face}" stroke="${on ? (th === 'chrome' ? '#4eeeff' : th === 'panel' ? '#080815' : '#ffd680') : (th === 'jazz' ? '#c18a46' : '#080815')}" stroke-width="${on ? 3 : 1}"/>${th === 'panel' && on ? `<path d="${cell(i)}" fill="url(#do${id})"/>` : ''}
          <circle cx="${x + 20}" cy="35" r="14" fill="${TYPE[type] ?? '#828ca5'}" stroke="${th === 'jazz' ? '#ffd680' : '#fcfcff'}" stroke-width="1.5"/>${text('\u03b1\u03b2\u03b3'[i], x + 20, 41, 20, { sw: 2.5, fill: '#fff' })}
          ${lines.map((l, k) => text(l, x + 40, (lines.length > 1 ? 31 : 41) + k * 17, big, { font, at: 'start', fill: ink, sw: th === 'panel' && on ? 0 : 1.5, fit: fit(l, big, font, cw - 48) })).join('')}`;
      }).join('');
    });
  }
  return { timer, nameplate, assist, star, burst, TYPE };
})();
