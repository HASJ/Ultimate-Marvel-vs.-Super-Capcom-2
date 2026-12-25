// Writes the C tables: select_geom.h from the numbers the pages gave, sel_look_tbl.h from the places of the cells. bake.cjs runs it.
const fs = require('node:fs'), path = require('node:path'), {list, WHEN, WHAT} = require('./moves.cjs');
const LAYOUTS = ['ribbon', 'globe', 'spread', 'reels'], THEMES = ['chrome', 'panel', 'jazz'], ASPECTS = ['169', '43'];
const num = v => { const s = String(+(+v).toFixed(4)); return s; }, real = v => (s => (s.includes('.') ? s : s + '.0') + 'f')(num(v));
const argb = c => { const h = c.slice(1); return '0x' + (h.length === 8 ? h.slice(6) + h.slice(0, 6) : 'ff' + h); };

// the type of a field from all its values: arrays as long as the longest, with <field>_n where lengths differ
function type(vals, name, out) {
    vals = vals.filter(v => v !== null && v !== undefined); const dims = [], vary = [];
    while (Array.isArray(vals[0])) { const n = vals.map(v => v.length); dims.push(Math.max(...n)); vary.push(Math.min(...n) !== Math.max(...n)); vals = vals.flat().filter(v => v !== null); }
    const v = vals[0]; if (typeof v === 'string') return {t: 'Uint32', dims, vary}; if (typeof v === 'number') return {t: vals.every(x => Number.isInteger(+num(x)) && Math.abs(x) < 32000) ? 'Sint16' : 'Float', dims, vary};
    const fields = Object.keys(v).map(k => [k, type(vals.map(x => x[k]), `${name}_${k.toUpperCase()}`, out)]), key = JSON.stringify(fields); let s = out.find(o => o.key === key); if (!s) { s = {key, name, fields}; out.push(s); } return {t: s.name, s, dims, vary};
}
const decl = (k, f) => { let o = `\t${f.t} ${k}${f.dims.map(d => `[${d}]`).join('')} ;\n`; f.vary.forEach((v, i) => { if (v) o += `\tUint8 ${k}_n${f.dims.slice(0, i).map(d => `[${d}]`).join('')} ;\n`; }); return o; };
function value(v, f, d = 0) {
    if (d < f.dims.length) { const a = v ?? []; return `{ ${(a.length ? a : [null]).map(x => value(x, f, d + 1)).join(a.length < 20 ? ', ' : ',\n\t\t\t')} }`; }
    if (v === null || v === undefined) return f.s ? `{ ${value(null, f.s.fields[0][1])} }` : '0'; if (f.t === 'Uint32') return argb(v); if (!f.s) return f.t === 'Float' ? real(v) : num(v);
    return `{ ${f.s.fields.flatMap(([k, g]) => { const c = [value(v[k], g)]; g.vary.forEach((q, i) => { if (q) c.push(count(v[k], i)); }); return c; }).join(', ')} }`;
}
const count = (v, i) => i === 0 ? String(v?.length ?? 0) : `{ ${v.map(x => count(x, i - 1)).join(', ')} }`;

// what the pages know of the paintings and of the assists' kinds
function paintings() {
    const at = f => fs.readFileSync(path.join(__dirname, 'pages', f), 'utf8'), roster = JSON.parse(at('roster.js').trim().replace(/^window\.ROSTER=/, '').replace(/;$/, '')), right = at('kit.js').match(/RIGHT = new Set\(\[(.*?)\]/)[1], kinds = at('themes.js').match(/const TYPE = \{(.*?)\}/)[1], rows = Array.from({length: 59}, () => '{ 0 }');
    for (const r of roster) rows[parseInt(r.id, 16)] = `{ ${r.w}, ${r.h}, { ${r.face.join(', ')} }, ${+right.includes(`'${r.name}'`)} }`;
    return `
/* the paintings: size, the face (middle x, y, width), whether it looks to the right as drawn (side 0 has to look right, side 1 left;
   every sprite looks left as drawn) */
typedef struct { Sint16 w, h, face[3] ; Uint8 right ; } SEL_PAINTING ;
#ifdef SEL_GEOM_PAINTINGS
static const SEL_PAINTING sel_paintings[59] = {
${rows.map((r, i) => (i % 4 ? ' ' : '\t') + r + ',' + (i % 4 === 3 || i === 58 ? '\n' : '')).join('')}} ;
#endif

/* the colour of an assist's kind, by the kind's name in the movelists; 0xff828ca5 for any other */
static const struct { const char *name ; Uint32 colour ; } sel_assist_kinds[] = {
${[...kinds.matchAll(/'?([\w -]+?)'?: '#(\w{6})'/g)].map(m => `\t{ "${m[1].trim()}", 0xff${m[2]} },`).join('\n')}
} ;
`;
}

function geometry(geoms) {
    let o = `/* Made by tools/select_bake/bake.cjs from its pages: do not edit. tools/select_bake/format.md says what every number is.
   Places are in units of the pages' stage, 1280 wide: SEL_UNIT and SEL_LEFT take them to the 640 x 480 screen. */
#ifndef SELECT_GEOM_H
#define SELECT_GEOM_H

enum { SEL_RIBBON, SEL_GLOBE, SEL_SPREAD, SEL_REELS, SEL_LAYOUTS } ;
enum { SEL_CHROME, SEL_PANEL, SEL_JAZZ, SEL_THEMES } ;
enum { SEL_WIDE, SEL_TALL, SEL_ASPECTS } ;		/* 16:9 (1280 x 720 units), 4:3 (1280 x 960) */

/* A file asks for the tables it uses: SEL_GEOM_ENGINE for what is not of one layout, SEL_GEOM_RIBBON, _GLOBE, _SPREAD, _REELS */
#ifdef SEL_GEOM_ENGINE
/* screen x = SEL_LEFT[aspect] + x * SEL_UNIT[aspect], screen y = y * SEL_UNIT[aspect] */
static const Float SEL_UNIT[SEL_ASPECTS] = { 0.6666667f, 0.5f } ;
static const Float SEL_LEFT[SEL_ASPECTS] = { -106.6666667f, 0.0f } ;
#endif

/* the entrances */
enum { ${WHEN.map(w => 'SEL_ON_' + w).join(', ')} } ;
enum { ${WHAT.map(w => 'SEL_MV_' + w).join(', ')} } ;
typedef struct { Float t, x, y, sx, sy, rot, alpha, bright, reveal ; } SEL_KEY ;
typedef struct {
	Uint8 layout, theme, when, what ;
	Sint16 start, step, len ;		/* ms; step: later by this for each member */
	Uint8 steps, per, alt, into ;		/* a number of steps in place of the curve; the curve is of each stretch between keys; y and rot change sign from member to member; the thing flies into its banner */
	Uint8 keys ;
	Float turn, ease[4], pivot[2] ;		/* rot more for each member where rot is not 0; the curve's two points */
	SEL_KEY key[6] ;
} SEL_MOVE ;
#ifdef SEL_GEOM_ENGINE
#define SEL_MOVES ${list.length}
static const SEL_MOVE sel_moves[SEL_MOVES] = {
${list.map(m => `\t{ ${m.layout}, ${m.theme}, SEL_ON_${m.when}, SEL_MV_${m.what}, ${m.start}, ${m.step}, ${Math.round(m.len)}, ${m.steps}, ${m.per}, ${m.alt}, ${m.into}, ${m.keys.length}, ${real(m.turn)}, { ${m.ease.map(real).join(', ')} }, { ${m.pivot.map(real).join(', ')} }, { ${m.keys.map(k => `{ ${['t', 'x', 'y', 'sx', 'sy', 'rot', 'alpha', 'bright', 'reveal'].map(f => real(k[f])).join(', ')} }`).join(', ')} } },`).join('\n')}
} ;
` + paintings() + '#endif\n';
    // what every layout has alike is one type for all, which the engine takes from any of them
    const known = [], first = LAYOUTS.map(l => geoms[l]).find(g => g); let shared = 0;
    if (first) { for (const [k, name] of [['name', 'SEL_NAME_TEXT'], ['assist', 'SEL_ASSIST_TEXT'], ['clock', 'SEL_CLOCK_FACE'], ['art_shadow', 'SEL_SHADOW']]) type(LAYOUTS.flatMap(l => Object.values(geoms[l] ?? {}).map(g => g[k])), name, known);
        shared = known.length; o += `\n/* ---- in every layout */\n${known.map(s => `typedef struct {\n${s.fields.map(([k, g]) => decl(k, g)).join('')}} ${s.name} ;\n`).join('')}`; }
    for (const l of LAYOUTS) { const all = THEMES.flatMap(t => ASPECTS.map(a => geoms[l]?.[`${t}-${a}`])); if (all.some(g => !g)) { console.log(`no numbers of ${l}: select_geom.h not written`); return null; } const N = `SEL_${l.toUpperCase()}`, f = type(all, N + '_GEOM', known), out = known.splice(shared);
        o += `\n/* ---- ${l} */\n#ifdef SEL_GEOM_${l.toUpperCase()}\n${out.map(s => `typedef struct {\n${s.fields.map(([k, g]) => decl(k, g)).join('')}} ${s.name} ;\n`).join('')}static const ${f.t} sel_${l}_geom[SEL_THEMES][SEL_ASPECTS] = {\n${[0, 1, 2].map(t => `\t{\n\t\t${value(all[t * 2], f)},\n\t\t${value(all[t * 2 + 1], f)},\n\t},\n`).join('')}} ;\n#endif\n`; }
    return o + '\n#endif\n';
}

const DIR = [[0, -1], [0, 1], [-1, 0], [1, 0]], WAY = ['up', 'down', 'left', 'right'];
// the rule of kit.js's act.move, on the cells' boxes [id, middle x, middle y, width]
function step(cells, from, dx, dy) {
    const [, x, y, w] = from; let best, wrap, far;
    for (const c of cells) { if (c === from) continue; const [, a, b] = c, along = (a - x) * dx + (b - y) * dy, off = Math.abs((a - x) * dy) + Math.abs((b - y) * dx);
        if (along > w * .3 && off < along * 1.2 + w * .3) { const v = along + off * 2.5; if (!best || v < best[0]) best = [v, c]; }
        const v = along + off * 6; if (off < w * .6 && along < 0 && (!wrap || v < wrap[0])) wrap = [v, c]; if (along < 0 && (!far || v < far[0])) far = [v, c]; }
    return best ? [best[1][0]] : wrap ? [wrap[1][0]] : far ? [far[1][0], 'far'] : [-1];
}
function neighbours(places) {
    const all = LAYOUTS.map(l => { const cells = places[l], next = Array.from({length: 59}, () => [-1, -1, -1, -1]); let far = 0; for (const c of cells) DIR.forEach((d, i) => { const [to, how] = step(cells, c, ...d); next[c[0]][i] = to; if (how) far++; });
        const ids = cells.map(c => c[0]), bad = []; let rings = [], strays = 0, small = 99;
        for (const i of ids) { const seen = new Set([i]), q = [i]; while (q.length) for (const n of next[q.pop()]) if (n >= 0 && !seen.has(n)) { seen.add(n); q.push(n); } if (seen.size !== 56) bad.push(`${i} reaches ${seen.size}`);
            for (const d of [0, 1, 2, 3]) { if (next[i][d] < 0 || next[i][d] === i) { bad.push(`${i} ${WAY[d]} goes nowhere`); continue; } const trail = [i]; let at = next[i][d]; while (!trail.includes(at)) { trail.push(at); at = next[at][d]; } const ring = trail.length - trail.indexOf(at); if (at !== i) strays++; small = Math.min(small, ring); } }
        const lens = DIR.map((_, d) => { const r = new Set(); for (const i of ids) { let at = i; for (let k = 0; k < 60; k++) at = next[at][d]; const c = [at]; for (let n = next[at][d]; n !== at; n = next[n][d]) c.push(n); r.add(Math.min(...c) + ':' + c.length); } return `${WAY[d]} ${[...r].map(v => v.split(':')[1]).join(' ')}`; });
        console.log(`${l}: ${cells.length} cells, ${bad.length ? 'WRONG: ' + bad.join(', ') : 'all 56 reached from each, every direction goes on'}; ${far} by the wider wrap; the rings: ${lens.join('; ')}; ${strays} of 224 walks end in a ring that leaves out their start; shortest ring ${small}`); if (bad.length || cells.length !== 56) process.exitCode = 1; return {l, next, small, strays}; });
    return `/* Made by tools/select_bake/bake.cjs from its pages: do not edit. The cell next to each character's in the new select screens,
   up, down, left, right; -1 for a character that has no cell. The layouts: ribbon, globe, spread, reels (sel_look 1 to 4).
   Every direction leads on from every cell, and all 56 can be reached from each. A walk in one direction ends in a ring, which may
   leave out the cell it began in (${all.map(a => `${a.l}: shortest ring ${a.small}, ${a.strays} walks of 224`).join('; ')}):
   a loop that looks for a free character has to stop after 56 steps. */
static const Sint8 sel_look_next[4][59][4] = {
${all.map(a => `\t{	/* ${a.l} */\n${a.next.map((n, i) => `\t\t{ ${n.join(', ')} },${i % 4 === 3 ? '' : ''}`).join('\n').replace(/\},\n\t\t\{/g, (m, o, s) => m).split('\n').reduce((r, x, i) => { const k = Math.floor(i / 4); r[k] = (r[k] ? r[k] + ' ' : '\t\t') + x.trim() + (i % 4 === 3 || i === 58 ? `\t/* 0x${(k * 4).toString(16).padStart(2, '0')} */` : ''); return r; }, []).join('\n')}\n\t},`).join('\n')}
} ;
`;
}
module.exports = (geoms, out) => {
    const g = geometry(geoms); if (g) fs.writeFileSync(path.join(out, 'select_geom.h'), g); if (LAYOUTS.every(l => geoms.places?.[l])) fs.writeFileSync(path.join(out, 'sel_look_tbl.h'), neighbours(geoms.places)); else console.log('no places of some layout: sel_look_tbl.h not written');
};
if (require.main === module) module.exports(JSON.parse(fs.readFileSync(path.join(__dirname, 'out', 'geom.json'))), path.join(__dirname, 'out'));
