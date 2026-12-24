// Bakes the smoke the meter's fire goes out in, fight_smoke.deflate: how dense it is, and how lit.
// Run with plain Node: node bake_smoke.cjs [OUT.deflate] [RAW.bin] [LOOK.ppm]. Everything is seeded, so the same bytes
// come out each time. fight_hud_smoke.c reads it, and shares the numbers marked "shared".
//
// It is real smoke: hot gas comes off a row of dying flames into a slab of air as long as the bar, some 40 pixels deep,
// and the air is moved by it. It has depth because smoke in a flat world is all threads: what makes a soft, round body
// is the many folds that lie behind one another, and the shadow the upper ones throw on the lower.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');

const SHEET_W = 1024, FRAME_W = 256, FRAME_H = 84, ACROSS = 4, FRAMES = 24, GUARD = 2;     // shared
const FRAME_TICKS = 4;                              // shared: frame n is the smoke n * FRAME_TICKS after its birth
const TILE = 232;                                   // shared: a tile's width in pixels, the whole bar's. It goes round
const TALL = 62;                                    // shared: a frame's height
// shared: how high above the cells' top a frame's lower edge is. It follows the smoke up as the smoke leaves the bar
const foot = frame => -3 + 13 * smooth(7, 19, frame);
const TEXEL = TILE / (FRAME_W - 2 * GUARD), ROW = TALL / FRAME_H;       // pixels a texel, across and up
const NX = 200, CELL = TILE / NX, NY = Math.ceil(84 / CELL), NZ = Math.ceil(42 / CELL);     // the air: cells, pixels a cell
// shared: Panel Break's drawings of it: how many texels across, how many side by side, how many, and the ticks each is held
const INK_W = 340, INK_ACROSS = 3, DRAWINGS = 18, INK_TICKS = 5;
const drawnAt = n => 2 * Math.floor((INK_TICKS * n + 3) / 2);           // shared: the tick a drawing is of, about the middle of its time
const STEP = 2, LEAD = 8;                           // ticks a step, and the ticks it has burned before the first frame

const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x));
const mix = (a, b, t) => a + (b - a) * t;
const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
const wrap = (i, n) => ((i % n) + n) % n;

function hash(x, y, z, seed) {
    let h = Math.imul(x, 0x27d4eb2d) ^ Math.imul(y, 0x165667b1) ^ Math.imul(z, 0x9e3779b1) ^ Math.imul(seed, 0x85ebca6b);
    h = Math.imul(h ^ (h >>> 15), 0x2c1b3c6d);
    h = Math.imul(h ^ (h >>> 12), 0x297a2d39);
    return (h ^ (h >>> 15)) >>> 0;
}
const roll = (i, c) => hash(i, c, 5, 31) / 4294967296;

// Gradient noise, about -1 to 1. x is in cells, nx of them round the tile
function noise(x, y, z, nx, seed) {
    const ix = Math.floor(x), iy = Math.floor(y), iz = Math.floor(z);
    const fx = x - ix, fy = y - iy, fz = z - iz;
    const fade = t => t * t * t * (t * (t * 6 - 15) + 10);
    const corner = (i, j, k) => {
        const h = hash(wrap(ix + i, nx), iy + j, iz + k, seed);
        const turn = (h & 0xffff) / 65536 * 2 * Math.PI, up = (h >>> 16) / 32768 - 1, flat = Math.sqrt(1 - up * up);
        return Math.cos(turn) * flat * (fx - i) + Math.sin(turn) * flat * (fy - j) + up * (fz - k);
    };
    const u = fade(fx), v = fade(fy), w = fade(fz);
    const row = (j, k) => mix(corner(0, j, k), corner(1, j, k), u);
    return 1.6 * mix(mix(row(0, 0), row(1, 0), v), mix(row(0, 1), row(1, 1), v), w);
}

// The air. x goes round the tile, y is up, z away from who looks
const SLICE = NX * NY, CELLS = SLICE * NZ;
const field = () => new Float32Array(CELLS);
const RIGHT = Int32Array.from({ length: NX }, (_, x) => (x + 1) % NX), LEFT = Int32Array.from({ length: NX }, (_, x) => (x + NX - 1) % NX);

// Where a cell's air was a step ago: the place in the grid and the eight shares, for read
let high = NY;      // rows of air that are worked out: up to a little above the smoke
let at = 0, over = 0, s0, s1, s2, s3, s4, s5, s6, s7;
function place(x, y, z) {
    if (x < 0) x += NX; else if (x >= NX) x -= NX;
    y = y < 0 ? 0 : y > NY - 1.001 ? NY - 1.001 : y;
    z = z < 0 ? 0 : z > NZ - 1.001 ? NZ - 1.001 : z;
    const ix = x | 0, iy = y | 0, iz = z | 0, fx = x - ix, fy = y - iy, fz = z - iz;
    at = iz * SLICE + iy * NX + ix, over = RIGHT[ix] - ix;
    const a = (1 - fy) * (1 - fz), b = fy * (1 - fz), c = (1 - fy) * fz, d = fy * fz;
    s0 = a * (1 - fx), s1 = a * fx, s2 = b * (1 - fx), s3 = b * fx, s4 = c * (1 - fx), s5 = c * fx, s6 = d * (1 - fx), s7 = d * fx;
}
function read(f) {
    const i = at, j = at + NX, k = at + SLICE, l = k + NX;
    return f[i] * s0 + f[i + over] * s1 + f[j] * s2 + f[j + over] * s3 + f[k] * s4 + f[k + over] * s5 + f[l] * s6 + f[l + over] * s7;
}

// Everything is carried along by the flow. What is seen goes there and back again, to take out the blur of one way
// (MacCormack)
function carry(flow, plain, sharp, lift) {
    const [u, v, w] = flow, all = [...plain, ...sharp], out = all.map(field);
    for (let z = 0; z < NZ; z++) for (let y = 0; y < high; y++) for (let x = 0, i = z * SLICE + y * NX; x < NX; x++, i++) {
        const py = y - (v[i] + lift) * STEP;
        if (py < -.5) continue;                     // it came in from below, clean
        place(x - u[i] * STEP, py, z - w[i] * STEP);
        for (let n = 0; n < all.length; n++) out[n][i] = read(all[n]);
    }
    for (let n = 0; n < sharp.length; n++) {
        const f = sharp[n], once = out[plain.length + n], best = field();
        for (let z = 0; z < NZ; z++) for (let y = 0; y < high; y++) for (let x = 0, i = z * SLICE + y * NX; x < NX; x++, i++) {
            const py = y - (v[i] + lift) * STEP;
            if (py < -.5) continue;
            place(x + u[i] * STEP, y + (v[i] + lift) * STEP, z + w[i] * STEP);
            const value = once[i] + (f[i] - read(once)) / 2;
            place(x - u[i] * STEP, py, z - w[i] * STEP);
            const j = at + NX, k = at + SLICE, l = k + NX;
            const lo = Math.min(f[at], f[at + over], f[j], f[j + over], f[k], f[k + over], f[l], f[l + over]);
            const hi = Math.max(f[at], f[at + over], f[j], f[j + over], f[k], f[k + over], f[l], f[l + over]);
            best[i] = value < lo ? lo : value > hi ? hi : value;
        }
        out[plain.length + n] = best;
    }
    return out;
}

// What flows in has to flow out: the pressure that sees to it, from the last step's on
const press = field(), pours = field();
function settle([u, v, w]) {
    const near = (z, y, x, i) => press[i - x + RIGHT[x]] + press[i - x + LEFT[x]] + press[y ? i - NX : i] + (y < high - 1 ? press[i + NX] : 0) + press[z ? i - SLICE : i] + press[z < NZ - 1 ? i + SLICE : i];
    for (let z = 0; z < NZ; z++) for (let y = 0; y < high; y++) for (let x = 0, i = z * SLICE + y * NX; x < NX; x++, i++)
        pours[i] = .5 * (u[i - x + RIGHT[x]] - u[i - x + LEFT[x]] + (y < high - 1 ? v[i + NX] : v[i]) - (y ? v[i - NX] : -v[i]) + (z < NZ - 1 ? w[i + SLICE] : -w[i]) - (z ? w[i - SLICE] : -w[i]));
    for (let round = 0; round < 14; round++) for (let half = 0; half < 2; half++)
        for (let z = 0; z < NZ; z++) for (let y = 0; y < high; y++) for (let x = (z + y + half) & 1, i = z * SLICE + y * NX + x; x < NX; x += 2, i += 2)
            press[i] += 1.75 * ((near(z, y, x, i) - pours[i]) / 6 - press[i]);
    for (let z = 0; z < NZ; z++) for (let y = 0; y < high; y++) for (let x = 0, i = z * SLICE + y * NX; x < NX; x++, i++) {
        u[i] -= .5 * (press[i - x + RIGHT[x]] - press[i - x + LEFT[x]]);
        v[i] -= .5 * ((y < high - 1 ? press[i + NX] : 0) - press[y ? i - NX : i]);
        w[i] -= .5 * (press[z < NZ - 1 ? i + SLICE : i] - press[z ? i - SLICE : i]);
    }
}

// f(x, y, z in pixels) over the grid, worked out at every fourth cell and drawn in between
function coarse(f) {
    const w = NX / 4, h = Math.ceil(NY / 4) + 1, d = Math.ceil(NZ / 4) + 1, few = new Float32Array(w * h * d), out = field();
    for (let z = 0, i = 0; z < d; z++) for (let y = 0; y < h; y++) for (let x = 0; x < w; x++, i++) few[i] = f(x * 4 * CELL, y * 4 * CELL, z * 4 * CELL);
    for (let z = 0, i = 0; z < NZ; z++) for (let y = 0; y < NY; y++) for (let x = 0; x < NX; x++, i++) {
        const ix = x >> 2, a = ((z >> 2) * h + (y >> 2)) * w, l = a + ix, r = a + (ix + 1) % w, fx = (x & 3) / 4, fy = (y & 3) / 4, k = h * w;
        out[i] = mix(mix(mix(few[l], few[r], fx), mix(few[l + w], few[r + w], fx), fy), mix(mix(few[l + k], few[r + k], fx), mix(few[l + k + w], few[r + k + w], fx), fy), (z & 3) / 4);
    }
    return out;
}

// The flames that go out, one a plume: where, how wide, how long and how hot. No two alike, and a tall one beside low ones
const PLUMES = 15;
const plumes = Array.from({ length: PLUMES }, (_, i) => {
    const big = [1, .2, .55, .1, .8, .35, 0, .5, .95, .3, .05, .7, .15, .45, .25][i];
    return { x: TILE * (i + .5 + .62 * (roll(i, 1) - .5)) / PLUMES, z: 21 + 14 * (roll(i, 2) - .5), r: mix(4, 6.6, big) * (.9 + .2 * roll(i, 3)),
        from: -LEAD + 9 * roll(i, 4) * (1 - big), lasts: mix(15, 31, big), hot: mix(.5, 1, big), big };
});

function burnOut() {
    let u = field(), v = field(), w = field(), warm = field(), smoke = field(), ox = field(), oy = field(), oz = field(), risen = 0;
    high = Math.ceil(30 / CELL);
    const frames = [], drawn = [], around = d => d - TILE * Math.round(d / TILE);
    for (let now = -LEAD; now <= (FRAMES - 1) * FRAME_TICKS; now += STEP) {
        if (now >= 0 && now % FRAME_TICKS === 0) frames.push([smoke, ox, oy, oz].map(f => f.slice()));
        for (let n = 0; n < DRAWINGS; n++) if (now === drawnAt(n)) drawn.push([smoke, ox, oy, oz].map(f => f.slice()));
        const rough = coarse((x, y, z) => noise(x / TILE * 26, y * .11 - now * .09, z * .11 + now * .04, 26, 3));
        for (let z = 0, i = 0; now < 34 && z < NZ; z++) for (let y = 0; y < NY; y++) for (let x = 0; x < NX; x++, i++) {
            const py = y * CELL, px = x * CELL, pz = z * CELL;
            if (py > 14) continue;
            let gas = 0, heat = 0;
            for (const p of plumes) {
                const t = (now - p.from) / p.lasts, dx = around(px - p.x - 3 * Math.sin(now * .13 + p.x)), dz = pz - p.z - 2.5 * Math.sin(now * .17 + p.x * 3);
                if (t < 0 || t > 1) continue;
                const q = Math.exp(-(dx * dx + dz * dz) / p.r / p.r) * smooth(0, .15, t) * smooth(1, .45, t) * smooth(6 + 8 * p.big, 0, py);
                gas += q, heat += q * p.hot;
            }
            // and a little all along the bar, that the flames leave behind where no plume stands
            const thin = .5 * smooth(16, 0, now) * smooth(-.35, .4, rough[i]) * smooth(9, 2, py) * Math.exp(-(pz - 21) * (pz - 21) / 60);
            const m = STEP * .3 * (gas * clamp(1 + 1.1 * rough[i], 0, 2) + thin);
            const fresh = 1 - Math.min(1, 1.5 * m);
            ox[i] *= fresh, oy[i] = mix(now * .55, oy[i], fresh), oz[i] *= fresh;
            smoke[i] += m * Math.max(0, 1.1 - smoke[i]), warm[i] += STEP * .3 * (heat * clamp(1 + 1.1 * rough[i], 0, 2) + .3 * thin) * Math.max(0, 1.2 - warm[i]);
        }
        // Hot air pulls up, and the air round it is never still
        const stir = STEP / CELL * (.012 + .03 * Math.exp(-Math.max(0, now) / 40));
        const push = [0, 1, 2].map(n => coarse((x, y, z) => stir * (noise(x / TILE * 9, (y - risen) * .04, z * .04 + now * .02, 9, 40 + n) + .9 * noise(x / TILE * 20, (y - risen) * .09, z * .09 + now * .04, 20, 50 + n))));
        for (let i = 0; i < CELLS; i++) u[i] += push[0][i], v[i] += push[1][i] + STEP * HEAT * warm[i] / CELL, w[i] += push[2][i];
        settle([u, v, w]);
        const lift = .56 * smooth(4, 34, now) * Math.exp(-now / 70) / CELL;
        risen += lift * CELL * STEP;
        // Whirls that leave no trace in the flow fold the smoke, where such as live on would only wind it up
        const calm = Math.exp(-Math.max(0, now) / 70) * smooth(-LEAD, 10, now), up = risen + .3 * now;
        const whirl = coarse((x, y, z) => calm / CELL / CELL * smooth(0, 10, y) * (FOLD1 * noise(x / TILE * 13, (y - up) * .056, z * .05 + now * .02, 13, 61) + FOLD2 * noise(x / TILE * 27, (y - up) * .116, z * .09 + now * .035, 27, 62)));
        const cu = u.slice(), cv = v.slice();
        for (let z = 0; z < NZ; z++) for (let y = 1; y < high - 1; y++) for (let x = 0, i = z * SLICE + y * NX; x < NX; x++, i++)
            cu[i] += (whirl[i + NX] - whirl[i - NX]) / 2, cv[i] -= (whirl[i - x + RIGHT[x]] - whirl[i - x + LEFT[x]]) / 2;
        // how far each bit of it has come is carried along, for the grain of it (frame)
        for (let i = 0; i < CELLS; i++) ox[i] += cu[i] * CELL * STEP, oy[i] += (cv[i] + lift) * CELL * STEP, oz[i] += w[i] * CELL * STEP;
        [u, v, w, warm, ox, oy, oz, smoke] = carry([cu, cv, w], [u, v, w, warm, ox, oy, oz], [smoke], lift);
        for (let i = CELLS - 1, top = 0; i >= 0; i--) {
            const y = Math.floor(i % SLICE / NX);
            if (smoke[i] > .01 && y > top) top = y;
            if (!i) high = Math.min(NY, top + Math.ceil(12 / CELL));
        }
        for (let i = 0; i < CELLS; i++) warm[i] *= 1 - STEP / 18, u[i] *= 1 - STEP / 45, v[i] *= 1 - STEP / 45, w[i] *= 1 - STEP / 45;
    }
    return [...frames, ...drawn];
}
const HEAT = .32, FOLD1 = 5.5, FOLD2 = 2.6;

// CACHE=FILE keeps the air's movement between two bakes, while only how it looks is worked on
const kept = process.env.CACHE, size = CELLS * 4, bytes = kept && fs.existsSync(kept) && fs.readFileSync(kept);
const part = n => new Float32Array(bytes.buffer.slice(bytes.byteOffset + n * size, bytes.byteOffset + (n + 1) * size));
const book = bytes ? Array.from({ length: FRAMES + DRAWINGS }, (_, k) => [0, 1, 2, 3].map(n => part(4 * k + n))) : burnOut();
if (kept && !bytes) fs.writeFileSync(kept, Buffer.concat(book.flat().map(f => Buffer.from(f.buffer))));

// What a frame shows, looked at from the front: how solid it is, and how much light comes back from it. The light falls
// from above, a little from the left and from the front, and gets less through what it has passed
const GRAIN = 1, MUCH = 1;
const SUN_X = -.5, SUN_Z = -.45;
// whole: it does not get thinner as it spreads, for the drawings, which cannot fade
function frame(state, now, whole) {
    const age = now / 92, left = field(), sun = field();
    const [smoke, ox, oy, oz] = state;
    // Its grain, which goes with it: the lumps and the holes. And it wears through here sooner and there later, first
    // of all at the foot, once the flames are out
    const thin = coarse((x, y, z) => {
        const n = noise(x / TILE * 7, y * .02, 0, 7, 91), low = y - (now - 34) * .4 - 9 * noise(x / TILE * 17, .5, z * .05, 17, 92);
        return .02 + .16 * Math.max(0, smooth(.3, 1.1, age + .22 * n)) + .9 * smooth(7, -7, low) * smooth(30, 44, now);
    });
    // As it spreads it lets more through: one plume sooner, another later
    const lets = x => whole ? 1 : mix(1, .66, smooth(.48, .9, age + .16 * noise(x / NX * 9, .3, .7, 9, 93)));
    const much = Float32Array.from({ length: NX }, (_, x) => { const n = noise(x / NX * 9, .3, .7, 9, 93); return MUCH * lets(x) * (whole ? 1 : smooth(1.02, .84, age + .12 * n)); });
    for (let z = 0, i = 0; z < NZ; z++) for (let y = 0; y < NY; y++) for (let x = 0; x < NX; x++, i++) {
        if (smoke[i] < .01) continue;
        const gx = (x * CELL - ox[i]) / TILE, gy = y * CELL - oy[i], gz = z * CELL - oz[i];
        const grain = .65 * noise(wrap(gx, 1) * 21, gy * .09, gz * .09, 21, 95) + .4 * noise(wrap(gx, 1) * 46, gy * .2, gz * .2, 46, 96);
        const d = smoke[i] * (1 + GRAIN * grain) - thin[i] - .12 * GRAIN * smooth(0, .3, age) * (1 + grain);
        left[i] = d > 0 ? d * d / (d + .06) * much[x] : 0;
    }
    // its folds stay dark when it is thin, or it would end as an even grey
    const deep = Float32Array.from({ length: NX }, (_, x) => lets(x)), shadow = .42 * CELL, veil = .2 * CELL;
    for (let y = NY - 1; y >= 0; y--) for (let z = 0; z < NZ; z++) for (let x = 0; x < NX; x++) {
        const i = z * SLICE + y * NX + x;
        if (y === NY - 1) { sun[i] = 1; continue; }
        const px = wrap(x + SUN_X, NX), pz = Math.max(0, z + SUN_Z), ix = Math.floor(px), iz = Math.min(NZ - 2, Math.floor(pz)), fx = px - ix, fz = pz - iz;
        const a = iz * SLICE + (y + 1) * NX, l = a + ix, r = a + (ix + 1) % NX;
        const past = j => sun[j] * Math.exp(-shadow * left[j] / deep[j % NX]);
        sun[i] = mix(mix(past(l), past(r), fx), mix(past(l + SLICE), past(r + SLICE), fx), fz);
    }
    const dense = new Float32Array(SLICE), lit = new Float32Array(SLICE);
    for (let i = 0; i < SLICE; i++) {
        let through = 1, sum = 0;
        for (let z = 0; z < NZ; z++) {
            const j = z * SLICE + i, a = 1 - Math.exp(-veil * left[j]);
            sum += through * a * sun[j], through *= 1 - a;
        }
        dense[i] = 1 - through, lit[i] = sum / Math.max(1e-4, 1 - through);
    }
    return { dense, lit };
}

// Between the cells of such a picture: curves, or the cells would show as facets
function look(f, x, y) {
    const ix = Math.floor(x), iy = Math.floor(y), fx = x - ix, fy = y - iy;
    const shares = t => [(1 - t) ** 3 / 6, (3 * t ** 3 - 6 * t * t + 4) / 6, (-3 * t ** 3 + 3 * t * t + 3 * t + 1) / 6, t ** 3 / 6];
    const sx = shares(fx), sy = shares(fy);
    let sum = 0;
    for (let j = 0; j < 4; j++) for (let i = 0; i < 4; i++) sum += sx[i] * sy[j] * f[clamp(iy + j - 1, 0, NY - 1) * NX + wrap(ix + i - 1, NX)];
    return sum;
}

// Panel Break's smoke is the same smoke, drawn: made a little simpler, cut into flat tones that the stage shows through,
// and gone over with a loose brush. The brush follows only the shaded side and a few folds, thick here and thin there and
// lifted off in between, so that no line ever closes round a shape. Paper white, grey and ink by how much light there is.
const FINE = 2;                     // each texel is worked out at that many places a side
// Each is its grey of 15 and how solid it is. Fresh off the flames the smoke is sooty and thick, or it would not be seen
// on a lit stage, and later its tones draw together. The brush gets fainter and finer before the tones do: over a fighter
// a line that is left alone looks like a scratch on him.
const tones = now => {
    const fresh = smooth(40, 22, now), late = smooth(42, 66, now), dry = smooth(34, 64, now);
    return { VEIL: [13 - 5 * fresh, .24 + .2 * fresh], SHADE: [5 - 3 * fresh + late, .46 + .24 * fresh],
        GREY: [10 - 3 * fresh, .46 + .22 * fresh], WHITE: [15 - fresh - late, .56 + .14 * fresh],
        INK: [1, mix(.68, .36, dry)], brush: mix(.85, .54, dry), soft: mix(.09, .12, late) };
};

// Smoothed over the cells next to it
function eased(f, times) {
    for (let from = f; times--; from = f) {
        f = new Float32Array(SLICE);
        for (let y = 0, i = 0; y < NY; y++) for (let x = 0; x < NX; x++, i++) {
            const up = y < NY - 1 ? i + NX : i, down = y ? i - NX : i, l = LEFT[x] - x, r = RIGHT[x] - x;
            f[i] = (4 * from[i] + 2 * (from[i + l] + from[i + r] + from[up] + from[down]) + from[up + l] + from[up + r] + from[down + l] + from[down + r]) / 16;
        }
    }
    return f;
}

// Calls drop for every place in the pieces of f that are smaller than a brush makes, or that lie nowhere on what on holds
function pieces(f, w, of, drop, on) {
    const seen = new Uint8Array(f.length);
    for (let i = 0; i < f.length; i++) {
        if (seen[i] || !of(f[i])) continue;
        const piece = [i];
        seen[i] = 1;
        for (let j = 0; j < piece.length; j++) {
            const x = piece[j] % w;
            for (const k of [x ? piece[j] - 1 : -1, x < w - 1 ? piece[j] + 1 : -1, piece[j] - w, piece[j] + w])
                if (k >= 0 && k < f.length && !seen[k] && of(f[k])) seen[k] = 1, piece.push(k);
        }
        if (piece.length < 22 * FINE * FINE || on && !piece.some(on)) piece.forEach(drop);
    }
}

function drawing(n) {
    const now = drawnAt(n), age = now / 92, { dense, lit } = frame(book[FRAMES + n], now, true), { VEIL, SHADE, GREY, WHITE, INK, brush, soft } = tones(now);
    const light = eased(dense.map((d, i) => d * lit[i]), 4), under = eased(dense, 4), haze = eased(dense, 6);
    const W = INK_W * FINE, H = FRAME_H * FINE, pw = TILE / (INK_W - 2 * GUARD) / FINE, ph = ROW / FINE, low = foot(now / FRAME_TICKS);
    const thick = new Float32Array(W * H), sun = new Float32Array(W * H), airy = new Float32Array(W * H);
    for (let row = 0, i = 0; row < H; row++) for (let col = 0; col < W; col++, i++) {
        const px = (col + .5 - GUARD * FINE) * pw, up = (H - row - .5) * ph + low, x = px / CELL - .5, y = Math.max(0, up / CELL - .5);
        // the more it has spread the more of it is worn through, here sooner and there later
        const worn = .055 + .2 * smooth(.45, 1.2, age + .2 * noise(px / TILE * 9, up * .03, .5, 9, 71)) + (.035 + .035 * smooth(.2, .6, age)) * noise((px + up * .35) / TILE * 36, up * .06 - now * .03, 1.5, 36, 72)
            + .16 * smooth(.35, .9, age) * smooth(24, 4, up - low - 8 * noise(px / TILE * 14, .5, 6.5, 14, 78));      // from below, to tails
        // what goes past the frame's top frays there
        const cut = smooth(low + TALL, low + TALL - 18, up + 9 * noise(px / TILE * 26, up * .08, 4.5, 26, 76)) * smooth(low - .5, low + 2, up + (now < 28 ? 9 : 0)) * (row >= FINE && row < H - FINE);
        thick[i] = look(dense, x, y) * cut - Math.max(.03, worn), airy[i] = look(haze, x, y) * cut - Math.max(.03, .75 * worn) - .16 * smooth(-.2, .5, noise((px - up * .7) / TILE * 34, up * .15 - now * .03, 5.5, 34, 77)), sun[i] = smooth(LO, HI, look(light, x, y) / Math.max(.02, look(under, x, y)));
    }
    // Bits too small to read as anything go, and so do holes that small
    pieces(thick, W, t => t > 0, i => thick[i] = -.01), pieces(thick, W, t => t <= 0, i => thick[i] = .01);
    pieces(airy, W, t => t > 0, i => airy[i] = -.01, i => thick[i] > 0), pieces(airy, W, t => t <= 0, i => airy[i] = .01);
    const out = new Uint8Array(INK_W * FRAME_H), solid = new Float32Array(INK_W * FRAME_H), grey = new Float32Array(INK_W * FRAME_H);
    for (let row = 0; row < FRAME_H; row++) for (let col = 0; col < INK_W; col++) {
        let a = 0, c = 0;
        for (let j = 0; j < FINE; j++) for (let i = 0; i < FINE; i++) {
            const at = (row * FINE + j) * W + col * FINE + i, l = col ? at - 1 : at, r = col < INK_W - 1 ? at + 1 : at, u = row ? at - W : at, d = row < FRAME_H - 1 ? at + W : at;
            const t = thick[at];
            // a thin haze goes on beyond the body, so that it is not cut out of paper
            // where the light falls on it, and never behind the brush line, which would be a crack in it
            if (t <= 0) {
                const hx = airy[r] - airy[l], hy = airy[u] - airy[d];
                if (airy[at] > 0 && hx * -.5 / pw + hy * .866 / ph < -.25 * Math.hypot(hx / pw, hy / ph)) a += VEIL[1], c += VEIL[0] * VEIL[1];
                continue;
            }
            const px = (col * FINE + i - GUARD * FINE) * pw, up = (H - row * FINE - j) * ph + low;
            const gx = (thick[r] - thick[l]) / 2 / pw, gy = (thick[u] - thick[d]) / 2 / ph, steep = Math.hypot(gx, gy) + 1e-5;
            const sx = (sun[r] - sun[l]) / 2 / pw, sy = (sun[u] - sun[d]) / 2 / ph, fold = Math.hypot(sx, sy) + 1e-5;
            // how far the edge faces away from the light, from above on the left
            const away = (gx * -.5 + gy * .866) / steep, hand = noise(px / TILE * 15, up * .07, now * .02, 15, 73);
            const edge = brush * 2.4 * smooth(-.15, .7, away + .8 * hand) * smooth(-.3, .2, hand + .3 * away), inner = brush * 1.9 * smooth(.2, .55, noise(px / TILE * 19, up * .08, 3 + now * .02, 19, 74)) * smooth(.04, .13, fold);
            const paint = t / steep < edge || Math.abs(sun[at] - .5) / fold < inner / 2 ? INK
                : t < soft ? VEIL : sun[at] > .58 ? WHITE : sun[at] > .27 ? GREY : SHADE;
            a += paint[1], c += paint[0] * paint[1];
        }
        const k = row * INK_W + col;
        solid[k] = a / FINE / FINE, grey[k] = a ? c / a : -1;
    }
    // Clear texels take the grey of their neighbours, or every edge would get a dark seam
    for (let row = 0, k = 0; row < FRAME_H; row++) for (let col = 0; col < INK_W; col++, k++) {
        let g = grey[k];
        for (let j = -1, most = 0; g < 0 && j < 2; j++) for (let i = -1; i < 2; i++) {
            const y = row + j, x = col + i;
            if (y >= 0 && y < FRAME_H && x >= 0 && x < INK_W && solid[y * INK_W + x] > most) most = solid[y * INK_W + x], out[k] = Math.round(grey[y * INK_W + x]) << 4;
        }
        if (g >= 0) out[k] = Math.round(g) << 4 | Math.round(solid[k] * 15);
    }
    return out;
}

const LO = .12, HI = .95;
const HALF = Math.ceil(FRAMES / ACROSS) * FRAME_H, INKS = 510;      // shared
const sheet = new Uint8Array(SHEET_W * (HALF * 2 + INKS));
for (let n = 0; n < DRAWINGS; n++) {
    const cel = drawing(n);
    if (process.env.SAY) console.log('drawing', n, 'solid', (cel.reduce((sum, c) => sum + (c & 15), 0) / 15 / cel.length).toFixed(4));
    for (let y = 0; y < FRAME_H; y++)
        sheet.set(cel.subarray(y * INK_W, (y + 1) * INK_W), (2 * HALF + Math.floor(n / INK_ACROSS) * FRAME_H + y) * SHEET_W + n % INK_ACROSS * INK_W);
}
for (let k = 0; k < FRAMES; k++) {
    const { dense, lit } = frame(book[k], k * FRAME_TICKS), left = (k % ACROSS) * FRAME_W, top = Math.floor(k / ACROSS) * FRAME_H;
    const said = { lo: 99, hi: 0, sum: 0, d: [0, 0, 0] };
    for (let row = 0; row < FRAME_H; row++) {
        for (let col = 0; col < FRAME_W; col++) {
            const x = (wrap(col - GUARD, FRAME_W - 2 * GUARD) + .5) * TEXEL / CELL - .5;
            const up = (FRAME_H - row - .5) * ROW + foot(k), y = up / CELL - .5, high = TALL + foot(k);
            const i = (top + row) * SHEET_W + left + col;
            // below the cells' top it goes on as it is there, and the frame's edges never cut it
            const edge = smooth(foot(k), foot(k) + 2 + k * .3, up) * smooth(high, high - 8, up) * (row > 0);
            // the fire's light, from below, while there is some
            const glow = Math.max(0, 1 - k * FRAME_TICKS / 30) * Math.exp(-Math.max(0, up) / 6);
            const light = smooth(LO, HI, look(lit, x, y) + .4 * glow);
            sheet[i] = Math.round(clamp(look(dense, x, Math.max(0, y)) * edge) * 31), sheet[i] *= sheet[i] > 1;
            // where it is thin its light is told in coarser steps, which nobody sees and which pack better
            const shades = sheet[i] > 8 ? 15 : sheet[i] > 2 ? 5 : 1;
            sheet[HALF * SHEET_W + i] = sheet[i] ? shades > 1 ? Math.round(light * shades) * 15 / shades : 8 : 0;
            if (sheet[i] > 5) said.lo = Math.min(said.lo, up), said.hi = Math.max(said.hi, up);
            if (sheet[i]) said.sum++, said.d[Math.min(2, Math.floor(light * 3))] += sheet[i];
        }
    }
    if (process.env.SAY) console.log(k * FRAME_TICKS, 'from', said.lo.toFixed(0), 'to', said.hi.toFixed(0), 'filled', (said.sum / FRAME_W / FRAME_H).toFixed(2), 'dark mid lit', said.d.map(v => (v / 31 / FRAME_W / FRAME_H).toFixed(3)).join(' '));
}

const packed = zlib.deflateRawSync(sheet, { level: 9 });
fs.writeFileSync(process.argv[2] || path.join(__dirname, 'fight_smoke.deflate'), packed);
if (process.argv[3]) fs.writeFileSync(process.argv[3], sheet);
if (process.argv[4]) {
    const px = Buffer.alloc(SHEET_W * (HALF + INKS) * 3);
    for (let i = 0; i < SHEET_W * (HALF + INKS); i++) {
        const b = i % 512 < 256 ? [18, 18, 30] : [215, 120, 80], ink = i >= SHEET_W * HALF && sheet[HALF * SHEET_W + i];
        const a = i < SHEET_W * HALF ? sheet[i] / 31 * .75 : (ink & 15) / 15, c = i < SHEET_W * HALF ? mix(20, 245, sheet[HALF * SHEET_W + i] / 15) : (ink >> 4) * 17;
        for (let j = 0; j < 3; j++) px[3 * i + j] = mix(b[j], c, a);
    }
    fs.writeFileSync(process.argv[4], Buffer.concat([Buffer.from(`P6 ${SHEET_W} ${HALF + INKS} 255\n`), px]));
}
console.log((process.cpuUsage().user / 1e6).toFixed(0), 's of the processor');
console.log(`${FRAMES} frames, ${packed.length} bytes packed`);
