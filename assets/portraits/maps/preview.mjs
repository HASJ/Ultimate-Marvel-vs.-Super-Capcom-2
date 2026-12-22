// The full-art maps in a browser: node preview.mjs full|v2 SCRATCH
// Writes DIR/preview.html and one data file per fighter in DIR/preview, all ignored by Git.
import {readFileSync, writeFileSync, existsSync, mkdirSync} from 'node:fs';
import {deflateRawSync} from 'node:zlib';
import {fileURLToPath} from 'node:url';

process.chdir(fileURLToPath(new URL('.', import.meta.url)));
const [dir, scratch] = process.argv.slice(2);
if (!['full', 'v2'].includes(dir) || !scratch) throw Error('node preview.mjs full|v2 SCRATCH');
mkdirSync(dir + '/preview', {recursive: true});
const list = [];
for (const name of JSON.parse(readFileSync('roster.json'))) {
  const layer = scratch + '/look/' + dir + '-' + name + '.json';
  if (!existsSync(dir + '/' + name + '.lut') || !existsSync(layer)) { console.warn('not built: ' + name); continue; }
  const m = JSON.parse(readFileSync(layer)), lut = readFileSync(dir + '/' + name + '.lut');
  if (lut.length !== m.w * m.h * 4) throw Error(name + ': the LUT and its layers are from different builds');
  const row = {name, label: m.label, w: m.w, h: m.h, left: m.left, top: m.top, bust: m.bust, colors: m.colors, sprite: m.sprite, map: deflateRawSync(lut, {level: 9}).toString('base64')};
  writeFileSync(dir + '/preview/' + name + '.js', 'got(' + JSON.stringify(row) + ')\n');
  list.push([name, m.label]);
}
writeFileSync(dir + '/preview.html', readFileSync('viewer_full.html', 'utf8').replace('/*LIST*/', () => JSON.stringify(list)));
console.log(list.length + ' fighters in ' + dir + '/preview.html');
