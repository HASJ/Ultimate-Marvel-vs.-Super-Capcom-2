// Bakes the meter's flame book, fight_fire.deflate: one byte of heat a texel, 1024 by 512, raw deflate.
// Run with plain Node: node bake_fire.cjs [OUT.deflate] [RAW.bin]. The noise is seeded, so the same bytes come out
// each time. fight_hud_fire.c reads it, and shares the numbers marked "shared".
//
// Layout. 28 frames of 256 by 64 texels, four across and seven down, in reading order; 2 texels are one game pixel.
//   A frame's columns 2 to 253 are one tile of 252 texels (126 pixels), which repeats along the bar; the two columns
//   outside each edge repeat the far side, so that bilinear reads at the seam never touch the next frame.
//   A frame's fire stands on the top of row 60. Rows 0 and 1 are cold and rows 60 to 63 go on below the base.
//   Frame 27 runs into frame 0. A frame lasts 3.5 ticks, so the book is 98 ticks long.
// The strip under the frames, from row 448, holds a soft round spark in its first 32 by 32 texels.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');

const SHEET_W = 1024, SHEET_H = 512, FRAME_W = 256, FRAME_H = 64, ACROSS = 4;
const FRAMES = 28, GUARD = 2, BASE_ROW = 60, FRAME_TICKS = 3.5;     // shared
const TILE = 126, LOOP = FRAMES * FRAME_TICKS;                      // pixels, ticks
// The gas leaves the base at RISE pixels a tick and gains GAIN more a pixel, as hot air does. Both shared.
const RISE = 0.5, GAIN = 0.03;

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

// Gradient noise, about -1 to 1, on a lattice that repeats after nx, ny and nz cells. The three coordinates are parts
// of a whole tile, a whole loop and a whole loop again, which is what makes the book tile and close exactly.
function noise(px, py, pz, nx, ny, nz, seed) {
    const x = px * nx, y = py * ny, z = pz * nz;
    const ix = Math.floor(x), iy = Math.floor(y), iz = Math.floor(z);
    const fx = x - ix, fy = y - iy, fz = z - iz;
    const fade = t => t * t * t * (t * (t * 6 - 15) + 10);
    const corner = (i, j, k) => {
        const h = hash(wrap(ix + i, nx), wrap(iy + j, ny), wrap(iz + k, nz), seed);
        const turn = (h & 0xffff) / 65536 * 2 * Math.PI, up = (h >>> 16) / 32768 - 1, flat = Math.sqrt(1 - up * up);
        return Math.cos(turn) * flat * (fx - i) + Math.sin(turn) * flat * (fy - j) + up * (fz - k);
    };
    const u = fade(fx), v = fade(fy), w = fade(fz);
    const row = (j, k) => mix(corner(0, j, k), corner(1, j, k), u);
    return 1.6 * mix(mix(row(0, 0), row(1, 0), v), mix(row(0, 1), row(1, 1), v), w);
}

// The heat at x pixels along the tile, y above the base, at a moment t of the loop
function heat(x, y, t) {
    const age = Math.log(Math.max(0.2, 1 + GAIN * y / RISE)) / GAIN;    // ticks since this gas left the base
    const up = Math.max(0, y);
    const rise = (age - t) / LOOP, now = t / LOOP;
    // The gas is pushed about more the higher it is: a broad sway, then a curl
    const sway = noise(x / TILE, rise, now, 5, 4, 3, 11) * (0.8 + 0.24 * up);
    const curl = noise((x + sway) / TILE, rise, now, 13, 9, 4, 12) * (0.5 + 0.13 * up);
    const at = (x + sway + curl) / TILE;
    // Tongues stand along the lines where a slow noise crosses zero: broad at the foot, drawn to a point above
    const spine = Math.abs(noise(at, rise, now, 12, 3, 4, 13));
    const tongue = 1 - spine * (0.8 + 0.15 * up);
    // How high the fire reaches here; it swells and drops as gusts travel through it
    const gust = 25 + 24 * noise(x / TILE, rise, now, 7, 3, 5, 14) + 8 * noise(at, rise, now, 21, 6, 5, 15);
    const reach = 29 * Math.tanh(Math.max(6, gust) / 29);
    const cooled = Math.pow(up / reach, 1.8);
    // Cold air bitten into it from the sides, which is what parts the tips from the body
    const bite = noise(at, rise, now, 19, 13, 6, 16) * 0.5 + noise(at, rise, now, 34, 22, 7, 17) * 0.25;
    const h = 0.36 + 0.92 * tongue - 1.12 * cooled + bite * (0.25 + 0.045 * up);
    // It lifts off its base raggedly, so that nothing drawn from it has a straight foot
    const foot = smooth(1, 5, y + 1.5 * noise(x / TILE, rise, now, 15, 9, 5, 18));
    return clamp(h) * foot * smooth(27.5, 23, y);
}

const sheet = new Uint8Array(SHEET_W * SHEET_H);
for (let k = 0; k < FRAMES; k++) {
    const left = (k % ACROSS) * FRAME_W, top = Math.floor(k / ACROSS) * FRAME_H;
    for (let row = 0; row < FRAME_H; row++) {
        for (let col = 0; col < FRAME_W; col++) {
            const x = (wrap(col - GUARD, FRAME_W - 2 * GUARD) + 0.5) / 2, y = (BASE_ROW - row - 0.5) / 2;
            const v = row < 2 ? 0 : heat(x, y, k * FRAME_TICKS);
            sheet[(top + row) * SHEET_W + left + col] = Math.round(v * 63) * 255 / 63;  // 64 steps pack far smaller
        }
    }
}
for (let row = 0; row < 32; row++) {
    for (let col = 0; col < 32; col++) {
        const r = Math.hypot(col - 15.5, row - 15.5) / 15;
        sheet[(448 + row) * SHEET_W + col] = Math.round(255 * clamp(1.7 * Math.pow(Math.max(0, 1 - r), 1.6)));
    }
}

const packed = zlib.deflateRawSync(sheet, {level: 9});
fs.writeFileSync(process.argv[2] || path.join(__dirname, 'fight_fire.deflate'), packed);
if (process.argv[3]) fs.writeFileSync(process.argv[3], sheet);
console.log(`${FRAMES} frames, ${packed.length} bytes packed`);
