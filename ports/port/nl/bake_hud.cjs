// Rebuild fight_hud.deflate after editing the atlas. Run with Node and playwright-core,
// passing a Chromium executable as the first argument. Normal game builds use the baked art.
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');
const {chromium} = require('playwright-core');

(async () => {
    const browser = await chromium.launch({executablePath: process.argv[2], headless: true});
    try {
        const page = await browser.newPage();
        const svg = fs.readFileSync(path.join(__dirname, 'fight_hud.svg'), 'utf8');
        const data = await page.evaluate(async src => {
            const image = new Image();
            image.src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(src);
            await image.decode();
            const canvas = document.createElement('canvas');
            canvas.width = image.width;
            canvas.height = image.height;
            const ctx = canvas.getContext('2d');
            ctx.drawImage(image, 0, 0);
            const pixels = ctx.getImageData(0, 0, image.width, image.height).data;
            const out = new Uint16Array(pixels.length / 4);
            for (let i = 0; i < out.length; i++) {
                const [r, g, b, a] = pixels.subarray(i * 4, i * 4 + 4);
                out[i] = (a >> 4) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | (b >> 4);
            }
            return Array.from(out);
        }, svg);
        if (data.length !== 1024 * 512) throw new Error('Expected a 1024 x 512 atlas');
        const raw = Buffer.alloc(data.length * 2);
        data.forEach((x, i) => raw.writeUInt16LE(x, i * 2));
        fs.writeFileSync(path.join(__dirname, 'fight_hud.deflate'), zlib.deflateRawSync(raw, {level: 9}));
    } finally {
        await browser.close();
    }
})();
