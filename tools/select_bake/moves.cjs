// The entrances, as data: what the pages do with animate() and @keyframes, written out for the game. Values are of side 0; side 1
// mirrors x and rot. Lengths in ms, x and y in stage units, scale and rot round the pivot (parts of the thing's box).
const ENDS = {x: 0, y: 0, sx: 1, sy: 1, rot: 0, alpha: 1, bright: 1, reveal: 1};
const WHEN = ['IN', 'CURSOR', 'PICK', 'JOIN', 'FULL'];
const WHAT = ['BACK', 'FRAMES', 'ROSTER', 'PLATES', 'CLOCK', 'ART', 'ART_LEAVE', 'BANNER', 'BANNER_NAME', 'SPRITE', 'ASSIST', 'NAME', 'FLASH', 'SHAKE', 'HIT'];
const EASE = {linear: [0, 0, 1, 1], ease: [.25, .1, .25, 1], in: [.42, 0, 1, 1], out: [0, 0, .58, 1]};
const list = [];
// themes: a letter each, c p j. o: { start, step: later by this a member, ease, steps, per: the easing is of every stretch between keys,
// alt: the first key's y and rot change sign from member to member, turn: rot more a member in the first keys, pivot, into: the thing flies into its banner }
const add = (layout, themes, when, what, len, keys, o = {}) => { for (const t of themes) list.push({layout, theme: 'cpj'.indexOf(t), when, what, start: o.start ?? 0, step: o.step ?? 0, len, ease: typeof o.ease === 'string' ? EASE[o.ease] : o.ease ?? EASE.linear, steps: o.steps ?? 0, per: +!!o.per, alt: +!!o.alt, into: +!!o.into, turn: o.turn ?? 0, pivot: o.pivot ?? [.5, .5], keys: keys.map((k, i) => ({t: i / (keys.length - 1), ...ENDS, ...(k.s ? {sx: k.s, sy: k.s} : {}), ...k}))}); };
const HOP = [{}, {t: .4, y: -26}, {}], FADE = [{}, {alpha: 0}];

// ---- the Ribbon
{ const L = 0, e = [.2, .8, .2, 1], CH = [{y: -620, bright: 2.4}, {t: .6, bright: 1.9}, {}], PA = [{s: 1.5, rot: -7, alpha: 0}, {t: .65, s: .97}, {}], JA = [{y: 46, alpha: 0}, {}];
  add(L, 'c', 'CURSOR', 'ART', 170, [{x: -34, alpha: .2}, {}], {ease: e}); add(L, 'p', 'CURSOR', 'ART', 110, [{s: 1.05}, {}], {ease: e}); add(L, 'j', 'CURSOR', 'ART', 320, [{x: -34, alpha: .2}, {}], {ease: e});
  for (const [w, o] of [['JOIN', {}], ['FULL', {start: 200, step: 150}]]) { add(L, 'c', w, 'BANNER', 560, CH, {ease: [.16, .9, .3, 1], alt: 1, ...o}); add(L, 'p', w, 'BANNER', 280, PA, {ease: [.3, 0, .2, 1], alt: 1, ...o}); add(L, 'j', w, 'BANNER', 850, JA, {ease: [.2, .7, .2, 1], ...(w === 'FULL' ? {start: 380, step: 260} : {})}); }
  add(L, 'c', 'FULL', 'ART_LEAVE', 220, [{}, {x: -420, alpha: 0}], {ease: 'in'}); add(L, 'p', 'FULL', 'ART_LEAVE', 220, [{}, {s: 1.12, alpha: 0}], {ease: 'in'}); add(L, 'j', 'FULL', 'ART_LEAVE', 420, [{}, {x: -420, alpha: 0}], {ease: 'in'});
  add(L, 'c', 'FULL', 'FLASH', 420, [{alpha: 0}, {t: .1, alpha: .85}, {alpha: 0}], {start: 720}); add(L, 'p', 'FULL', 'FLASH', 420, [{alpha: 0}, {t: .1, alpha: .85}, {alpha: 0}], {start: 760});
  add(L, 'cpj', 'FULL', 'SPRITE', 340, HOP, {start: 250, step: 150, ease: 'out'}); add(L, 'cp', 'FULL', 'BANNER_NAME', 220, [{y: 14, alpha: 0}, {}], {start: 640, step: 90, ease: 'out'}); add(L, 'j', 'FULL', 'BANNER_NAME', 220, [{y: 14, alpha: 0}, {}], {start: 900, step: 90, ease: 'out'});
  add(L, 'c', 'PICK', 'ASSIST', 260, [{x: -460, alpha: 0}, {}], {start: 160, ease: e}); add(L, 'p', 'PICK', 'ASSIST', 260, [{s: .6, rot: -3, alpha: 0}, {t: .7, s: 1.05}, {}], {start: 160, ease: e}); add(L, 'j', 'PICK', 'ASSIST', 260, [{y: 24, alpha: 0}, {}], {start: 160, ease: e}); }
// ---- the Globe
{ const L = 1, j = [{y: 16, alpha: 0}, {}], je = [.2, .7, .2, 1], ce = [.1, .9, .2, 1], F = {c: [420, [{y: -640}, {t: .46}, {t: .62, y: -22}, {t: .78}, {t: .89, y: -6}, {}]], p: [240, [{s: 1.5, rot: -9, alpha: 0}, {}], {steps: 3, pivot: [.5, 0]}], j: [800, [{sy: 0}, {t: .7, sy: 1.015}, {}], {ease: [.2, .8, .2, 1], per: 1, pivot: [.5, 0]}]};
  add(L, 'c', 'CURSOR', 'ART', 300, [{x: -170, reveal: 0}, {t: .6, x: -68}, {}], {ease: ce}); add(L, 'p', 'CURSOR', 'ART', 200, [{x: -50, s: 1.14, rot: -4}, {}], {steps: 3, pivot: [.5, .9]}); add(L, 'j', 'CURSOR', 'ART', 550, j, {ease: je});
  for (const w of ['CURSOR', 'JOIN']) { add(L, 'cp', w, 'SPRITE', 220, [{x: -60, alpha: 0}, {t: .4, x: -36}, {}], {steps: 5}); add(L, 'j', w, 'SPRITE', 500, j, {start: 100, ease: 'ease'}); }
  add(L, 'c', 'PICK', 'ASSIST', 240, [{x: -440}, {}], {ease: ce}); add(L, 'p', 'PICK', 'ASSIST', 200, [{y: 50, rot: -6, s: 1.15}, {}], {steps: 3}); add(L, 'j', 'PICK', 'ASSIST', 400, j, {ease: 'ease'});
  add(L, 'cj', 'CURSOR', 'NAME', 250, [{x: -40, alpha: .2}, {}], {ease: 'ease'}); add(L, 'p', 'CURSOR', 'NAME', 160, [{x: -40, alpha: .2}, {}], {steps: 3});
  for (const t of 'cpj') { add(L, t, 'JOIN', 'BANNER', F[t][0], F[t][1], {...F[t][2], start: 90}); add(L, t, 'FULL', 'BANNER', F[t][0], F[t][1], {...F[t][2], step: 130}); }
  for (const w of ['JOIN', 'FULL']) { add(L, 'c', w, 'ART_LEAVE', 260, [{}, {t: .6, alpha: .9, s: .628}, {s: .38, alpha: 0}], {ease: [.7, 0, .3, 1], into: 1}); add(L, 'p', w, 'ART_LEAVE', 190, [{}, {t: .6, alpha: .9, s: .628}, {s: .38, alpha: 0}], {steps: 4, into: 1}); add(L, 'j', w, 'ART_LEAVE', 520, [{}, {t: .6, alpha: .9, s: .628}, {s: .38, alpha: 0}], {ease: [.5, 0, .2, 1], into: 1}); }
  add(L, 'cpj', 'FULL', 'BANNER_NAME', 300, [{y: 12, alpha: 0}, {}], {start: 500, ease: 'ease'});
  add(L, 'c', 'FULL', 'SPRITE', 220, [{x: -60, alpha: 0}, {t: .4, x: -36}, {}], {start: 260, step: 130, steps: 5}); add(L, 'p', 'FULL', 'SPRITE', 200, [{y: -90, alpha: 0}, {t: .3, y: -63}, {}], {start: 160, step: 130, steps: 3}); add(L, 'j', 'FULL', 'SPRITE', 500, j, {start: 260, step: 130, ease: 'ease'});
  add(L, 'c', 'FULL', 'HIT', 750, [{}, {}], {start: 300}); add(L, 'p', 'FULL', 'HIT', 300, FADE, {steps: 3}); add(L, 'j', 'FULL', 'HIT', 1300, [{alpha: 0}, {t: .35}, {alpha: 0}], {ease: 'ease', per: 1}); add(L, 'p', 'FULL', 'SHAKE', 320, [{x: 7, y: -6}, {x: -6, y: 5}, {x: 4, y: 3}, {x: -2, y: -2}, {}], {start: 100, steps: 1, per: 1}); }
// ---- the Spread (its panels slide to their new places in 420 ms, .3 .9 .25 1; a sprite and a plate that change place, too)
{ const L = 2, e = [.2, .9, .3, 1], h = [.5, 0, .4, 1];
  add(L, 'c', 'CURSOR', 'ART', 170, [{x: -46, alpha: 0}, {}], {ease: e}); add(L, 'p', 'CURSOR', 'ART', 130, [{s: 1.09, rot: -2, alpha: .3}, {}], {ease: e}); add(L, 'j', 'CURSOR', 'ART', 280, [{y: 10, alpha: 0}, {}], {ease: e});
  add(L, 'cpj', 'JOIN', 'ART_LEAVE', 220, FADE, {ease: 'ease'}); add(L, 'cpj', 'FULL', 'ART_LEAVE', 220, FADE, {ease: 'ease'});
  add(L, 'c', 'FULL', 'BANNER', 300, [{y: 480}, {t: .8, y: -12}, {t: .9, y: 4}, {}], {start: 260, step: 150, ease: h}); add(L, 'p', 'FULL', 'BANNER', 300, [{s: 2.1, rot: -13, alpha: 0}, {t: .12, s: 1.9, rot: -11}, {t: .75, s: .95}, {}], {start: 260, step: 150, ease: h, turn: 9}); add(L, 'j', 'FULL', 'BANNER', 620, [{y: 70, alpha: 0}, {}], {start: 260, step: 200, ease: [.2, .8, .2, 1]});
  add(L, 'cp', 'FULL', 'FLASH', 260, [{alpha: .85}, {alpha: 0}], {start: 476, step: 150}); add(L, 'j', 'FULL', 'FLASH', 700, [{alpha: .35}, {alpha: 0}], {start: 706, step: 200}); add(L, 'cp', 'FULL', 'SHAKE', 190, [{}, {x: -4, y: 9}, {x: 2, y: -4}, {}], {start: 485, step: 150});
  add(L, 'cp', 'FULL', 'SPRITE', 320, HOP, {start: 470, step: 150, ease: 'out'}); add(L, 'j', 'FULL', 'SPRITE', 320, HOP, {start: 694, step: 200, ease: 'out'}); add(L, 'cpj', 'PICK', 'ASSIST', 300, [{y: 68, alpha: 0}, {}], {ease: [.3, .9, .25, 1]}); add(L, 'cpj', 'FULL', 'BANNER_NAME', 300, [{y: 50, alpha: 0}, {}], {ease: [.3, .9, .25, 1]}); }
// ---- the Reels (a card opens in 130 ms, out; a sprite changes place in 320 ms, .3 .9 .4 1)
{ const L = 3, e = [.2, .8, .2, 1], M = {c: [200, [{x: -70, reveal: 0}, {}], [{y: -612}, {}], [{}, {x: -260, alpha: 0}]], p: [150, [{s: 1.14, rot: -2, alpha: 0}, {t: .6, s: .98}, {}], [{s: 1.25, alpha: 0}, {t: .6, s: .97}, {}], [{}, {s: 1.3, rot: -3, alpha: 0}]], j: [320, [{x: -26, alpha: 0}, {}], [{y: 40, alpha: 0}, {}], [{}, {y: -24, alpha: 0}]]};
  for (const t of 'cpj') { const [ms, art, strip, leave] = M[t]; for (const w of ['CURSOR', 'JOIN']) add(L, t, w, 'ART', ms, art, {ease: e, pivot: [.5, 1]}); add(L, t, 'CURSOR', 'ART_LEAVE', ms * 1.4, FADE, {ease: e}); for (const w of ['JOIN', 'FULL']) add(L, t, w, 'ART_LEAVE', ms * 1.4, leave, {ease: e, pivot: [.5, 1]}); add(L, t, 'JOIN', 'BANNER', ms * 1.5, strip, {ease: e}); add(L, t, 'FULL', 'BANNER', Math.round(ms * 1.7), strip, {ease: e, start: 120, step: 130}); }
  add(L, 'cpj', 'PICK', 'ASSIST', 200, [{x: 60, alpha: 0}, {}], {ease: e, start: 160}); add(L, 'cpj', 'FULL', 'BANNER_NAME', 260, [{y: -60, alpha: 0}, {}], {ease: e, start: 420, step: 130}); add(L, 'cpj', 'JOIN', 'SPRITE', 300, [{s: 2}, {}], {ease: e, pivot: [.5, .95]}); add(L, 'cpj', 'FULL', 'SPRITE', 460, [{y: -720}, {t: .7}, {t: .84, y: -14}, {}], {ease: 'in', start: 360, step: 130}); }
// ---- the way in. Not in the pages (only the Reels' rails are): made here, 800 ms at the most. The way out is this backwards in half the time.
{ const how = {c: {ease: [.16, .9, .3, 1]}, p: {steps: 4}, j: {ease: [.2, .7, .2, 1]}}, len = {c: 420, p: 240, j: 620};
  for (const t of 'cpj') { const m = (L, what, keys, start = 0) => add(L, t, 'IN', what, len[t], keys, {...how[t], start}); for (const L of [0, 1, 2, 3]) add(L, t, 'IN', 'BACK', 200, [{alpha: 0}, {}]);
    m(0, 'FRAMES', [{y: 420}, {}]); m(0, 'ROSTER', [{y: 420}, {}]); m(0, 'PLATES', [{y: 240}, {}], 100); m(0, 'CLOCK', [{s: .5, alpha: 0}, {}], 160);
    m(1, 'FRAMES', [{y: -760}, {}]); m(1, 'ROSTER', [{s: .6, alpha: 0}, {}], 60); m(1, 'PLATES', [{x: -700}, {}], 100); m(1, 'CLOCK', [{y: 200}, {}], 160);
    m(2, 'FRAMES', [{y: -600}, {}]); m(2, 'ROSTER', [{y: 420}, {}], 60); m(2, 'PLATES', [{y: 160}, {}], 120); m(2, 'CLOCK', [{y: -180}, {}], 160);
    m(3, 'FRAMES', [{y: -900}, {}]); add(3, t, 'IN', 'ROSTER', 380, [{y: -100}, {}], {ease: [.2, .8, .2, 1]}); m(3, 'PLATES', [{x: -560}, {}], 120); m(3, 'CLOCK', [{s: .5, alpha: 0}, {}], 160); } }
module.exports = {list, WHEN, WHAT};
