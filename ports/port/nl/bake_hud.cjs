// Rebuild fight_hud.deflate after editing the atlas. Run with Node and playwright-core,
// passing a Chromium executable as the first argument. Normal game builds use the baked art.
// The file holds two texels a game pixel, then one: ARGB4444, each drawn from the SVG at its own size.
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');
const {chromium} = require('playwright-core');

const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];

// A slow gradient: neighbours close in colour, but not all the same. Not in near black, where a step is a visible dot.
function gradient(px, w, h, x, y) {
    let most = 0;
    const i = (y * w + x) * 4;
    if (Math.max(px[i], px[i + 1], px[i + 2]) <= 32) return false;
    for (const [dx, dy] of [[-1, 0], [1, 0], [0, -1], [0, 1], [-2, 0], [2, 0], [0, -2], [0, 2]]) {
        const nx = x + dx, ny = y + dy;
        if (nx < 0 || ny < 0 || nx >= w || ny >= h) return false;
        for (let c = 0; c < 4; c++) most = Math.max(most, Math.abs(px[i + c] - px[(ny * w + nx) * 4 + c]));
    }
    return most > 0 && most <= 24;
}

// Clear texels take the colour of the art beside them, so a renderer that blends without weighing by alpha
// darkens no edge.
function bleed(px, w, h) {
    for (let pass = 0; pass < 3; pass++) {
        const from = px.slice();
        for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
            const i = (y * w + x) * 4;
            if (from[i + 3] || from[i] || from[i + 1] || from[i + 2]) continue;
            const sum = [0, 0, 0];
            let n = 0;
            for (let ny = Math.max(y - 1, 0); ny <= Math.min(y + 1, h - 1); ny++)
                for (let nx = Math.max(x - 1, 0); nx <= Math.min(x + 1, w - 1); nx++) {
                    const j = (ny * w + nx) * 4, weight = pass ? 1 : from[j + 3];
                    if (!weight || !(from[j + 3] || from[j] || from[j + 1] || from[j + 2])) continue;
                    n += weight;
                    for (let c = 0; c < 3; c++) sum[c] += from[j + c] * weight;
                }
            if (n) for (let c = 0; c < 3; c++) px[i + c] = Math.round(sum[c] / n);
        }
    }
}

function pack(px, w, h) {
    const out = Buffer.alloc(w * h * 2);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
        const i = (y * w + x) * 4;
        const round = gradient(px, w, h, x, y) ? (BAYER[(y & 3) * 4 + (x & 3)] + .5) / 16 : .5;
        const four = c => Math.min(15, Math.floor(px[i + c] / 17 + round));
        out.writeUInt16LE(Math.round(px[i + 3] / 17) << 12 | four(0) << 8 | four(1) << 4 | four(2), (y * w + x) * 2);
    }
    return out;
}

(async () => {
    const browser = await chromium.launch({executablePath: process.argv[2], headless: true});
    try {
        const page = await browser.newPage();
        const svg = fs.readFileSync(path.join(__dirname, 'fight_hud.svg'), 'utf8');
        const size = 'width="1024" height="512"';
        if (!svg.includes(size)) throw new Error('Expected a 1024 x 512 atlas');
        const levels = [];
        for (const scale of [2, 1]) {
            const w = 1024 * scale, h = 512 * scale;
            const data = await page.evaluate(async src => {
                const image = new Image();
                image.src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(src);
                await image.decode();
                const canvas = document.createElement('canvas');
                canvas.width = image.width;
                canvas.height = image.height;
                const ctx = canvas.getContext('2d');
                ctx.drawImage(image, 0, 0);
                const bytes = ctx.getImageData(0, 0, image.width, image.height).data;
                let text = '';
                for (let i = 0; i < bytes.length; i += 32768) text += String.fromCharCode(...bytes.subarray(i, i + 32768));
                return btoa(text);
            }, svg.replace(size, `width="${w}" height="${h}"`));
            const px = new Uint8Array(Buffer.from(data, 'base64'));
            if (px.length !== w * h * 4) throw new Error(`Expected ${w} x ${h} pixels`);
            bleed(px, w, h);
            levels.push(pack(px, w, h));
        }
        const packed = zlib.deflateRawSync(Buffer.concat(levels), {level: 9});
        fs.writeFileSync(path.join(__dirname, 'fight_hud.deflate'), packed);
        console.log(`fight_hud.deflate: ${packed.length} bytes`);
    } finally {
        await browser.close();
    }
})();
