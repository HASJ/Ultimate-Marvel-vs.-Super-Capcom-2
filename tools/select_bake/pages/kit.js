/* The shared part of the select screen mockups: the data, the painting recolouring (the same maps and palettes the game
   uses), the sprite player, the selection flow, the inputs and the toolbar. A mockup only lays out and animates.

   Kit.run({ size:[1280,720], update(state, why, side) })
     The page has <div id="stage"> of that size (scaled to the window by the kit). update runs after every change of state;
     why: 'start' | 'cursor' | 'pick' (a colour button: the painting takes the palette) | 'assist' (the assist cursor moved)
     | 'join' (the member enters the team) | 'full' (the third one did) | 'undo' | 'scene' (jumped to a scene: no entrances)
     | 'theme' (state.theme changed; #stage[data-theme] is already set) | 'side' (the keyboard drives the other player).
   state.side[0|1] = { cur: name under the cursor, slot: 0..3 (the member being chosen; 3 = team complete),
     phase: 'browse' | 'assist' | 'done', colour: 0..5 or null while browsing (null = the painting's own colours),
     assist: 0..2, team: [{ name, colour, assist }] }
   state.theme: 'chrome' | 'panel' | 'jazz'.  state.active: the side the keyboard drives.  state.full: both teams complete.
   Cells: any element with data-char="name" inside #stage is a roster cell; the kit moves between them by their position on
   the screen (centres of their boxes), handles clicks, and sets the attributes data-cur="1|2|12" and data-in="1|2|12"
   (who has the cursor there / whose team it is in). */
const Kit = (() => {
  const MARVEL = ['wolverine', 'wolverine_bone', 'cyclops', 'storm', 'rogue', 'psylocke', 'gambit', 'iceman', 'colossus', 'cable', 'magneto', 'juggernaut', 'sabretooth', 'omega_red', 'marrow', 'silver_samurai', 'spiral', 'sentinel', 'spider_man', 'venom', 'hulk', 'captain_america', 'ironman', 'war_machine', 'doctor_doom', 'thanos', 'blackheart', 'shumagorath'];
  const roster = {}; for (const r of ROSTER) roster[r.name] = r;
  const CAPCOM = ['ryu', 'ken', 'akuma', 'chun_li', 'guile', 'nash', 'cammy', 'zangief', 'dhalsim', 'm_bison', 'sakura', 'dan', 'morrigan', 'felicia', 'anakaris', 'bb_hood', 'hiryu', 'captain_commando', 'megaman', 'roll', 'tron', 'kobun', 'jill', 'jin', 'hayato', 'ruby_heart', 'sonson', 'amingo'];
  // the button of each colour in the game (sel_color_get, src/select.c), and the key that stands for it here
  const BUTTONS = [{ key: 'A', name: 'LP', colour: 0 }, { key: 'S', name: 'HP', colour: 2 }, { key: 'D', name: 'A1', colour: 4 }, { key: 'Z', name: 'LK', colour: 1 }, { key: 'X', name: 'HK', colour: 3 }, { key: 'C', name: 'A2', colour: 5 }];
  const ASSISTS = [{ id: 'alpha', sign: '\u03b1' }, { id: 'beta', sign: '\u03b2' }, { id: 'gamma', sign: '\u03b3' }];
  const base = new URL('.', document.currentScript.src).href, q = new URLSearchParams(location.search);
  const art = q.has('art') ? new URL(q.get('art').replace(/\/?$/, '/'), location.href).href : base;     // paint/, face/ and sprite/ are not in the repo: ?art=<url of previews/select-screen>
  // ?aspect=43: the stage is 1280 x 960, so half a game pixel a unit as wide, and a composition of its own in the 240 spare rows
  const tall = q.get('aspect') === '43' ? 240 : 0; document.getElementById('stage').dataset.aspect = tall ? '43' : '169';
  const still = q.has('still');
  // The paintings that look to the right as drawn; all the others look to the left. Every sprite looks to the left.
  const RIGHT = new Set(['cable', 'colossus', 'cyclops', 'ken', 'ironman', 'storm', 'shumagorath', 'magneto', 'jill']);
  // whether a painting or face must be mirrored to look inwards from a side: side 0 (left half) looks right, side 1 left
  const flip = (name, side) => RIGHT.has(name) !== (side === 0);

  // ---- files
  const wait = {}, loads = {};
  window.got = d => wait['p' + d.name](d); window.gotSprite = d => wait['s' + d.name](d);
  const script = (k, src) => loads[k] ??= new Promise((ok, no) => { wait[k] = ok; const s = document.createElement('script'); s.src = art + src; s.onerror = no; document.head.append(s); });
  const image = src => new Promise((ok, no) => { const i = new Image(); i.onload = () => ok(i); i.onerror = no; i.src = src; });
  const inflate = async b64 => new Uint8Array(await new Response(new Blob([Uint8Array.from(atob(b64), c => c.charCodeAt(0))]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer());

  // ---- paintings: a canvas of the painting's own size (roster[name].w x h) for a colour, null for the original
  const maps = {}, painted = {};
  const map = name => maps[name] ??= script('p' + name, `paint/${name}.js`).then(async d => ({ d, lut: await inflate(d.map) }));
  function painting(name, colour) {
    return painted[name + colour] ??= (async () => {
      const r = roster[name], c = document.createElement('canvas'); c.width = r.w; c.height = r.h;
      const x = c.getContext('2d');
      if (colour == null) { x.drawImage(await image(`${art}paint/${name}.webp`), 0, 0); return c; }
      const { d, lut } = await map(name), pal = d.colors[colour], im = x.createImageData(r.w, r.h), o = im.data;
      for (let i = 0; i < lut.length; i += 4) {
        const p = pal[lut[i]] ?? pal[0], s = pal[lut[i + 1]] ?? pal[0], t = lut[i + 2] / 255;
        o[i] = p[0] + (s[0] - p[0]) * t; o[i + 1] = p[1] + (s[1] - p[1]) * t; o[i + 2] = p[2] + (s[2] - p[2]) * t; o[i + 3] = lut[i + 3];
      }
      x.putImageData(im, 0, 0); return c;
    })();
  }
  /* Draws a painting into a canvas element, which must have a CSS size. opt.fit:
     'whole' (default): all of it inside the box, at opt.align [x, y] 0..1 ([.5, 1]: feet at the bottom, centred)
     'banner': fills the box, the face at opt.face [x, y] of the box ([.5, .3]), opt.zoom 1 = the face box's width is the box's
     opt.side: 0 | 1, REQUIRED: the half of the screen it is in; the kit mirrors it to look inwards (0 looks right, 1 left).
     opt.wipe: ms of a paint wipe from what the canvas shows to the new picture, bottom to top. */
  async function paint(cv, name, colour, opt = {}) {
    const want = name + '|' + colour + '|' + JSON.stringify(opt) + cv.clientWidth + 'x' + cv.clientHeight;
    if (cv._want === want) return; cv._want = want; opt = { ...opt, flip: flip(name, opt.side) };
    const src = await painting(name, colour); if (cv._want !== want) return;
    const k = 2, w = cv.clientWidth, h = cv.clientHeight, r = roster[name];
    const old = document.createElement('canvas'); old.width = Math.max(1, cv.width); old.height = Math.max(1, cv.height); old.getContext('2d').drawImage(cv, 0, 0);
    cv.width = w * k; cv.height = h * k;
    const x = cv.getContext('2d'); let s, dx, dy;
    if (opt.fit === 'banner') {
      const [fx, fy, fw] = r.face, at = opt.face ?? [.5, .3]; s = w / fw * (opt.zoom ?? 1);
      s = Math.max(s, w / r.w * .8); dx = w * at[0] - (opt.flip ? r.w - fx : fx) * s; dy = h * at[1] - fy * s;
    } else { const a = opt.align ?? [.5, 1]; s = Math.min(w / r.w, h / r.h); dx = (w - r.w * s) * a[0]; dy = (h - r.h * s) * a[1]; }
    const next = document.createElement('canvas'); next.width = cv.width; next.height = cv.height;
    const n = next.getContext('2d'); n.imageSmoothingQuality = 'high'; n.setTransform(k * (opt.flip ? -1 : 1), 0, 0, k, opt.flip ? w * k : 0, 0);
    n.drawImage(src, opt.flip ? w - dx - r.w * s : dx, dy, r.w * s, r.h * s);
    if (!opt.wipe || still) { x.drawImage(next, 0, 0); return; }
    const t0 = performance.now(), H = cv.height, W = cv.width, slant = H * .18;
    const step = now => {
      if (cv._want !== want) return;
      const t = Math.min(1, (now - t0) / opt.wipe), y = H + slant - (H + 2 * slant) * (1 - (1 - t) ** 2);
      const half = (below) => { x.beginPath(); x.moveTo(0, y + slant / 2); x.lineTo(W, y - slant / 2); x.lineTo(W, below ? H : 0); x.lineTo(0, below ? H : 0); x.closePath(); };
      x.clearRect(0, 0, W, H);
      x.save(); half(false); x.clip(); x.drawImage(old, 0, 0, W, H); x.restore();
      x.save(); half(true); x.clip(); x.drawImage(next, 0, 0); x.restore();
      if (t < 1) { x.save(); x.globalCompositeOperation = 'source-atop'; x.strokeStyle = '#fff'; x.lineWidth = H * .02; x.beginPath(); x.moveTo(0, y + slant / 2); x.lineTo(W, y - slant / 2); x.stroke(); x.restore(); requestAnimationFrame(step); }
      else { x.clearRect(0, 0, W, H); x.drawImage(next, 0, 0); }
    };
    requestAnimationFrame(step);
  }
  const clear = cv => { cv._want = ''; cv.width = cv.width; };

  // ---- sprites
  const sprites = {};
  const sprite = name => sprites[name] ??= script('s' + name, `sprite/${name}.js`).then(async d => {
    const im = await image('data:image/png;base64,' + d.png), c = document.createElement('canvas'); c.width = im.width; c.height = im.height;
    const x = c.getContext('2d', { willReadFrequently: true }); x.drawImage(im, 0, 0);
    const px = x.getImageData(0, 0, c.width, c.height).data, sheets = {};
    d.sheet = col => sheets[col] ??= (() => {
      const o = document.createElement('canvas'); o.width = c.width; o.height = c.height; const y = o.getContext('2d'), id = y.createImageData(c.width, c.height), pal = d.pal[col];
      for (let i = 0; i < px.length; i += 4) { const v = px[i]; if (!v) continue; const p = pal[v - 1]; id.data[i] = p[0]; id.data[i + 1] = p[1]; id.data[i + 2] = p[2]; id.data[i + 3] = 255; }
      y.putImageData(id, 0, 0); return o;
    })();
    return d;
  });
  const players = new Set();
  /* Shows a sprite in a canvas element with a CSS size: Kit.show(canvas, { name, colour, mode, scale, side, foot })
     mode: 'stand' (loops) | 'pose' (the taunt, then the win pose, then standing, again and again) | 'still' (one frame)
     scale: CSS pixels per sprite pixel (2 is about the game's own size at 720p; use whole numbers or halves), foot: [x, y]
     where the feet stand in the box, 0..1 ([.5, .96]), side: 0 | 1, REQUIRED (0 looks right, 1 left). Sprites are up to about 160
     px tall and poses reach wide, so give the canvas room. null in place of the options hides it. */
  async function show(cv, o) {
    if (!o) { players.delete(cv); cv._spr = null; cv.width = cv.width; return; }
    const key = JSON.stringify(o); if (cv._spr?.key === key) return;
    const was = cv._spr, me = cv._spr = { key, o };
    const d = await sprite(o.name); if (cv._spr !== me) return;
    me.d = d; me.row = 0; me.left = 0; me.seq = o.mode === 'pose' ? ['taunt', 'win', 'stand'].filter(a => d.anims[a]) : ['stand']; me.at = 0; me.loops = 0;
    if (was?.o && was.o.name === o.name && was.o.mode === o.mode && was.d) { me.row = was.row; me.at = was.at; me.left = was.left; }
    if (still && o.mode === 'pose') { me.at = 0; me.row = Math.floor(d.anims[me.seq[0]].length * .6); }
    players.add(cv); draw(cv);
  }
  function draw(cv) {
    const m = cv._spr, k = 2, w = cv.clientWidth, h = cv.clientHeight; if (!w) return;
    if (cv.width !== w * k || cv.height !== h * k) { cv.width = w * k; cv.height = h * k; }
    const x = cv.getContext('2d'), row = m.d.anims[m.seq[m.at]][m.row], [sx, sy, sw, sh, ox, oy] = m.d.at[row[0]], s = m.o.scale ?? 2, foot = m.o.foot ?? [.5, .96];
    x.setTransform(1, 0, 0, 1, 0, 0); x.clearRect(0, 0, cv.width, cv.height); x.imageSmoothingEnabled = false;
    x.setTransform(m.o.side === 0 ? -k : k, 0, 0, k, Math.round(w * foot[0]) * k, Math.round(h * foot[1]) * k);
    x.drawImage(m.d.sheet(m.o.colour ?? 0), sx, sy, sw, sh, -ox * s, -oy * s, sw * s, sh * s);
  }
  let last = 0;
  function tick(now) {
    const n = Math.min(6, Math.round((now - last) / 1000 * 60)); if (n > 0) last = now;
    if (n > 0 && !still) for (const cv of players) {
      const m = cv._spr; if (!m?.d || m.o.mode === 'still') continue; m.left += n; let moved = false;
      for (;;) {
        const a = m.d.anims[m.seq[m.at]]; if (m.left < a[m.row][1]) break;
        m.left -= a[m.row][1]; moved = true;
        if (++m.row >= a.length) { m.row = 0; const more = m.seq[m.at] === 'stand' && m.seq.length > 1 && ++m.loops < 3; if (!more) { m.loops = 0; m.at = (m.at + 1) % m.seq.length; } }
      }
      if (moved) draw(cv);
    }
    requestAnimationFrame(tick);
  }

  // ---- the flow
  const THEMES = [['chrome', 'Chrome Circuit'], ['panel', 'Panel Break'], ['jazz', 'After Hours']];
  const state = { theme: THEMES.some(t => t[0] === q.get('theme')) ? q.get('theme') : 'chrome', side: [0, 1].map(() => ({ cur: '', slot: 0, phase: 'browse', colour: null, assist: 0, team: [] })), active: 0, full: false };
  const DEMO = [[['hiryu', 0, 0], ['morrigan', 3, 1], ['ryu', 2, 0]], [['magneto', 0, 1], ['storm', 1, 0], ['spider_man', 3, 2]]];
  let spec, demo = 0;
  const reset = s => Object.assign(state.side[s], { slot: 0, phase: 'browse', colour: null, assist: 0, team: [], cur: DEMO[s][0][0] });
  function theme(name) { state.theme = name; document.getElementById('stage').dataset.theme = name; tell('theme', -1); }
  function tell(why, side) {
    state.full = state.side.every(p => p.phase === 'done');
    for (const c of document.querySelectorAll('#stage [data-char]')) {
      const n = c.dataset.char, on = f => [0, 1].filter(f).map(i => i + 1).join('');
      c.dataset.cur = on(i => state.side[i].cur === n && state.side[i].phase !== 'done'); c.dataset.in = on(i => state.side[i].team.some(m => m.name === n));
    }
    for (const i of [0, 1]) { const p = state.side[i]; if (p.cur) { map(p.cur); sprite(p.cur); } }
    spec.update(state, why, side); bar();
  }
  const act = {
    move(s, dx, dy) {
      const p = state.side[s];
      if (p.phase === 'assist') { p.assist = (p.assist + (dx || dy) + 3) % 3; return tell('assist', s); }
      if (p.phase !== 'browse') return;
      const cells = [...document.querySelectorAll('#stage [data-char]')], mid = c => { const b = c.getBoundingClientRect(); return [b.x + b.width / 2, b.y + b.height / 2, b.width]; };
      const from = cells.find(c => c.dataset.char === p.cur), [x, y, w] = mid(from); let best, wrap;
      for (const c of cells) {
        if (c === from) continue; const [a, b] = mid(c), along = (a - x) * dx + (b - y) * dy, off = Math.abs((a - x) * dy) + Math.abs((b - y) * dx);
        if (along > w * .3 && off < along * 1.2 + w * .3) { const v = along + off * 2.5; if (!best || v < best[0]) best = [v, c]; }
        const v = along + off * 6; if (off < w * .6 && along < 0 && (!wrap || v < wrap[0])) wrap = [v, c];
      }
      const to = best ?? wrap; if (to) { p.cur = to[1].dataset.char; tell('cursor', s); }
    },
    point(s, name) { const p = state.side[s]; if (p.phase === 'browse' && p.cur !== name) { p.cur = name; tell('cursor', s); } },
    pick(s, colour) { const p = state.side[s]; if (p.phase === 'browse') { p.colour = colour; p.phase = 'assist'; p.assist = 0; tell('pick', s); } else if (p.phase === 'assist') act.join(s); },
    recolour(s, colour) { const p = state.side[s]; if (p.phase === 'browse') act.pick(s, colour); else if (p.phase === 'assist') { p.colour = colour; tell('pick', s); } },
    join(s) {
      const p = state.side[s]; if (p.phase !== 'assist') return;
      p.team.push({ name: p.cur, colour: p.colour, assist: p.assist }); p.slot++;
      if (p.slot === 3) { p.phase = 'done'; return tell('full', s); }
      p.phase = 'browse'; p.colour = null; p.assist = 0; tell('join', s);
    },
    undo(s) {
      const p = state.side[s];
      if (p.phase === 'assist') { p.phase = 'browse'; p.colour = null; } else if (p.team.length) { const m = p.team.pop(); p.slot = p.team.length; p.phase = 'browse'; p.colour = null; p.cur = m.name; } else return;
      tell('undo', s);
    },
  };
  // browse: first pick, nobody chosen; picked: the second member has just been given its colour; two: two banners, browsing the third; full
  function scene(name) {
    demo++;
    for (const s of [0, 1]) {
      reset(s); const p = state.side[s], n = { browse: 0, picked: 1, two: 2, full: 3 }[name];
      for (const [c, col, a] of DEMO[s].slice(0, n)) p.team.push({ name: c, colour: col, assist: a });
      p.slot = n; const now = DEMO[s][Math.min(n, 2)]; p.cur = now[0];
      if (name === 'full') { p.phase = 'done'; p.colour = now[1]; } else if (name === 'picked' && s === 0) { p.phase = 'assist'; p.colour = now[1]; p.assist = 1; }
    }
    tell('scene', -1);
  }
  async function play() {
    const me = ++demo, nap = async ms => { await new Promise(r => setTimeout(r, ms)); if (me !== demo) throw 0; };
    try {
      for (;;) {
        for (const s of [0, 1]) { reset(s); state.side[s].cur = ['cable', 'chun_li'][s]; } tell('start', -1); await nap(1200);
        for (let i = 0; i < 3; i++) for (const s of [0, 1]) {
          const [name, col, a] = DEMO[s][i], all = [...document.querySelectorAll('#stage [data-char]')].map(c => c.dataset.char);
          for (let k = 0; k < 2; k++) { act.point(s, all[(all.indexOf(name) + 3 - k * 2) % all.length]); await nap(380); }
          act.point(s, name); await nap(1300); act.pick(s, col); await nap(1500);
          for (let k = 0; k < a; k++) { act.move(s, 1, 0); await nap(280); } await nap(300); act.join(s); await nap(900);
        }
        await nap(9000);
      }
    } catch (e) { if (e) throw e; }
  }

  // ---- the toolbar and the inputs
  let barEl;
  function bar() {
    if (!barEl) return; const p = state.side[state.active], pal = maps[p.cur];
    barEl.querySelectorAll('[data-look]').forEach(b => b.setAttribute('aria-pressed', b.dataset.look === state.theme));
    barEl.querySelectorAll('[data-side]').forEach(b => b.setAttribute('aria-pressed', +b.dataset.side === state.active));
    barEl.querySelectorAll('[data-colour]').forEach(b => {
      b.setAttribute('aria-pressed', p.phase !== 'browse' && p.colour === +b.dataset.colour); b.disabled = p.phase === 'done';
      pal?.then(m => { if (state.side[state.active].cur !== m.d.name) return; const c = m.d.colors[+b.dataset.colour].slice(1, 16).filter(v => Math.max(...v) - Math.min(...v) > 50); const at = i => `rgb(${(c[Math.floor(i * (c.length - 1))] ?? m.d.colors[+b.dataset.colour][4]).join()})`; b.querySelector('i').style.background = `linear-gradient(90deg,${at(.1)} 0 34%,${at(.5)} 34% 67%,${at(.9)} 67%)`; });
    });
  }
  function toolbar() {
    const css = document.createElement('style'); css.textContent = `
      html,body{margin:0;height:100%;background:#0d0d11;overflow:hidden} body{display:flex;flex-direction:column}
      #view{flex:1;min-height:0;position:relative;overflow:hidden} #stage{position:absolute;left:50%;top:50%;overflow:hidden;transform-origin:0 0}
      #stage [data-char]{cursor:pointer}
      #kitbar{display:flex;gap:6px 14px;flex-wrap:wrap;align-items:center;justify-content:center;padding:9px 12px;background:#16161c;color:#c9c9d4;font:13px/1.3 "Segoe UI",sans-serif}
      #kitbar div{display:flex;gap:4px;align-items:center} #kitbar button{font:inherit;color:#eee;background:#2a2a34;border:1px solid #3b3b48;border-radius:5px;padding:5px 9px;cursor:pointer;display:flex;gap:6px;align-items:center}
      #kitbar button:hover{background:#383846} #kitbar button[aria-pressed=true]{background:#e9e9f2;color:#111;border-color:#fff} #kitbar button:disabled{opacity:.4;cursor:default} #kitbar button:focus-visible{outline:2px solid #7ab8ff}
      #kitbar i{width:30px;height:12px;border-radius:2px;display:block}`; document.head.prepend(css);
    document.getElementById('stage').dataset.theme = state.theme;
    const stage = document.getElementById('stage'), view = document.createElement('div'); view.id = 'view'; stage.replaceWith(view); view.append(stage);
    stage.style.width = spec.size[0] + 'px'; stage.style.height = spec.size[1] + 'px';
    const fit = () => { const s = Math.min(view.clientWidth / spec.size[0], view.clientHeight / spec.size[1]); stage.style.transform = `scale(${s}) translate(-50%,-50%)`; }; new ResizeObserver(fit).observe(view);
    if (q.has('bare')) return;
    barEl = document.createElement('div'); barEl.id = 'kitbar';
    barEl.innerHTML = `<div><button data-play>Play demo</button>${[['browse', 'Browsing'], ['picked', 'Colour picked'], ['two', 'Two chosen'], ['full', 'Team complete']].map(([k, t]) => `<button data-scene="${k}">${t}</button>`).join('')}</div>
      <div>${THEMES.map(([k, t]) => `<button data-look="${k}">${t}</button>`).join('')}</div>
      <div>Control <button data-side="0">P1</button><button data-side="1">P2</button></div>
      <div>${BUTTONS.map(b => `<button data-colour="${b.colour}" title="${b.name}: key ${b.key}">${b.name}<i></i></button>`).join('')}</div>
      <div><button data-ok title="Enter">Confirm assist</button><button data-undo title="Backspace">Undo</button></div>`;
    document.body.append(barEl);
    barEl.addEventListener('click', e => {
      const b = e.target.closest('button'); if (!b) return; const d = b.dataset; b.blur();
      if ('play' in d) return play(); if (d.scene) return scene(d.scene); if (d.look) return theme(d.look); demo++;
      if (d.side) { state.active = +d.side; tell('side', state.active); } if (d.colour) act.recolour(state.active, +d.colour);
      if ('ok' in d) act.join(state.active); if ('undo' in d) act.undo(state.active);
    });
  }
  function run(s) {
    spec = s; toolbar(); requestAnimationFrame(tick);
    addEventListener('keydown', e => {
      if (e.ctrlKey || e.altKey || e.metaKey) return; const a = state.active, dir = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[e.key], b = BUTTONS.find(v => v.key === e.key.toUpperCase());
      if (dir) { demo++; act.move(a, ...dir); } else if (b) { demo++; act.pick(a, b.colour); } else if (e.key === 'Enter') { demo++; act.join(a); } else if (e.key === 'Backspace') { demo++; act.undo(a); } else if (e.key === 'Tab') { state.active ^= 1; tell('side', state.active); } else return;
      e.preventDefault();
    });
    document.getElementById('stage').addEventListener('click', e => {
      const c = e.target.closest('[data-char]'); if (!c) return; demo++; const p = state.side[state.active];
      if (p.phase === 'browse' && p.cur === c.dataset.char) act.pick(state.active, 0); else act.point(state.active, c.dataset.char);
    });
    const go = () => q.get('scene') ? scene(q.get('scene')) : play(); go();
  }
  const face = name => `${art}face/${name}.webp`, label = name => roster[name].label;
  /* HTML of roster cells: Kit.cells(names, side) -> <button data-char><img></button>..., the faces looking inwards from that
     half of the screen (side 0 looks right, 1 left). Lay them out and style them yourself. */
  const cells = (names, side) => names.map(n => `<button tabindex="-1" data-char="${n}" title="${label(n)}"><img alt="${label(n)}" src="${face(n)}" ${flip(n, side) ? 'style="transform:scaleX(-1)"' : ''}></button>`).join('');
  return { tall, sprite, flip, cells, theme, THEMES, MARVEL, CAPCOM, ROSTER: roster, BUTTONS, ASSISTS, run, state, act, scene, play, paint, clear, show, face, label, painting, still };
})();
