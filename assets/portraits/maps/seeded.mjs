// Seeded portrait maps (format.md, "Seeded maps").
// Each part of the fighter is marked by a few strokes on the art. Every stroke grows over the
// painting along the path of least colour change, so a part stops at the ink outlines and at the
// colour edges between parts. Each part's shading then follows its palette ramp: the painting's
// tones are spread over the ramp's slots in the proportions the idle sprite uses them.

// Last matching region wins. A null region leaves the grown part in place.
export function regionShapes(regions) {
  return [...regions].reverse().map(([part, path]) => [
    part,
    path.trim().split(/\s+/).map(point => point.split(',').map(Number)),
  ]);
}

function covered(x,y,points) {
  let inside=false;
  for (let i=0,j=points.length-1;i<points.length;j=i++) {
    const [u,v]=points[i], [a,b]=points[j];
    if ((v>y)!=(b>y) && x < u+(a-u)*(y-v)/(b-v)) inside=!inside;
  }
  return inside;
}
export function materialAt(regions,base,x,y) {
  for (const [key,points] of regions) if (covered(x,y,points)) return key;
  return base;
}
const lin = new Float64Array(256);
for (let i = 0; i < 256; i++) {
  const c = i / 255;
  lin[i] = c <= 0.04045 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4;
}

// OKLab of every pixel, as three planes
export function oklab(src, size) {
  const L = new Float32Array(size), A = new Float32Array(size), B = new Float32Array(size);
  for (let i = 0; i < size; i++) {
    const r = lin[src[4 * i]], g = lin[src[4 * i + 1]], b = lin[src[4 * i + 2]];
    const l = Math.cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const m = Math.cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const s = Math.cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    L[i] = 0.2104542553 * l + 0.793617785 * m - 0.0040720468 * s;
    A[i] = 1.9779984951 * l - 2.428592205 * m + 0.4505937099 * s;
    B[i] = 0.0259040371 * l + 0.7827717662 * m - 0.808675766 * s;
  }
  return [L, A, B];
}

// A binary heap of (cost, pixel) pairs
class Heap {
  constructor() { this.k = []; this.v = []; }
  push(k, v) {
    const K = this.k, V = this.v;
    let i = K.length;
    K.push(k); V.push(v);
    while (i > 0) {
      const p = (i - 1) >> 1;
      if (K[p] <= k) break;
      K[i] = K[p]; V[i] = V[p]; i = p;
    }
    K[i] = k; V[i] = v;
  }
  pop() {
    const K = this.k, V = this.v, top = V[0], topK = K[0];
    const k = K.pop(), v = V.pop();
    if (K.length) {
      let i = 0;
      const n = K.length;
      for (;;) {
        let c = 2 * i + 1;
        if (c >= n) break;
        if (c + 1 < n && K[c + 1] < K[c]) c++;
        if (K[c] >= k) break;
        K[i] = K[c]; V[i] = V[c]; i = c;
      }
      K[i] = k; V[i] = v;
    }
    this.lastKey = topK;
    return top;
  }
  get size() { return this.k.length; }
}

// The strokes as pixel lists in crop coordinates: "x,y x,y ..." in full-image coordinates,
// drawn with a radius of 3 pixels
function strokePixels(path, left, top, w, opaque) {
  const pts = path.trim().split(/\s+/).map(p => p.split(',').map(Number)).map(([x, y]) => [x - left, y - top]);
  const out = new Set();
  const dot = (x, y) => {
    for (let dy = -3; dy <= 3; dy++) for (let dx = -3; dx <= 3; dx++) {
      if (dx * dx + dy * dy > 9) continue;
      const X = Math.round(x + dx), Y = Math.round(y + dy);
      if (X < 0 || Y < 0 || X >= w || Y >= w) continue;
      const i = Y * w + X;
      if (opaque[i]) out.add(i);
    }
  };
  if (pts.length === 1) dot(...pts[0]);
  for (let k = 1; k < pts.length; k++) {
    const [x0, y0] = pts[k - 1], [x1, y1] = pts[k];
    const n = Math.max(1, Math.ceil(Math.hypot(x1 - x0, y1 - y0)));
    for (let t = 0; t <= n; t++) dot(x0 + (x1 - x0) * t / n, y0 + (y1 - y0) * t / n);
  }
  return [...out];
}

// Each opaque pixel's part: the stroke that reaches it most cheaply. A step costs 1, plus the
// colour change across it, plus how far the new pixel's hue lies from its stroke's own colour
// (weighted by the pixel's chroma, so ink and greys cost only their colour change).
export function grow(src, w, seeds, left, top, tune = {}) {
  const size = w * w;
  const STEP = tune.edge ?? 30, HUE = tune.hue ?? 120, TOL = tune.tolerance ?? 0.025;
  const opaque = new Uint8Array(size);
  for (let i = 0; i < size; i++) opaque[i] = src[4 * i + 3] > 160 ? 1 : 0;
  const [L, A, B] = oklab(src, size);
  const dist = new Float64Array(size).fill(Infinity);
  const owner = new Int32Array(size).fill(-1);
  const model = [];
  const heap = new Heap();
  seeds.forEach(([part, path], s) => {
    const px = strokePixels(path, left, top, w, opaque);
    if (!px.length) { console.warn("stroke off the art: " + part + " " + path); model.push([0, 0]); return; }
    let n = 0, a = 0, b = 0;
    for (const i of px) if (L[i] > 0.35) { a += A[i]; b += B[i]; n++; }
    if (!n) for (const i of px) { a += A[i]; b += B[i]; n++; }
    model.push([a / n, b / n]);
    for (const i of px) if (dist[i] > 0) { dist[i] = 0; owner[i] = s; heap.push(0, i); }
  });
  while (heap.size) {
    const i = heap.pop(), d = heap.lastKey;
    if (d > dist[i]) continue;
    const s = owner[i], [ma, mb] = model[s];
    const x = i % w;
    for (const j of [x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, i - w, i + w]) {
      if (j < 0 || j >= size || !opaque[j]) continue;
      const dE = Math.hypot(L[j] - L[i], A[j] - A[i], B[j] - B[i]);
      const chroma = Math.hypot(A[j], B[j]);
      const off = Math.hypot(A[j] - ma, B[j] - mb) * Math.min(1, chroma / 0.04);
      const nd = d + 1 + STEP * dE + HUE * Math.max(0, off - TOL);
      if (nd < dist[j]) { dist[j] = nd; owner[j] = s; heap.push(nd, j); }
    }
  }
  const keys = new Array(size);
  for (let i = 0; i < size; i++) if (opaque[i]) keys[i] = owner[i] >= 0 ? seeds[owner[i]][0] : null;
  return keys;
}

// The tone the existing maps measure: a weighted sum of the channels, with the white glow
// taken out of partly covered edge pixels
export function tone(src, i, [r, g, b, peak = 0]) {
  const a = src[i + 3], coverage = (a - 160) / 95;
  return ((src[i] * r + src[i + 1] * g + src[i + 2] * b + peak * Math.max(src[i], src[i + 1], src[i + 2])) * a / 255 - (1 - coverage) * 160) / coverage;
}

// A part's tone weights: the direction its colours vary most along (their first principal
// component), so a red part is measured mostly by its red channel and a green one by its green
export function weightsOf(src, idx) {
  let n = 0;
  const m = [0, 0, 0];
  for (const i of idx) { for (let k = 0; k < 3; k++) m[k] += src[4 * i + k]; n++; }
  if (n < 50) return [0.3, 0.59, 0.11];
  for (let k = 0; k < 3; k++) m[k] /= n;
  const C = [[0, 0, 0], [0, 0, 0], [0, 0, 0]];
  for (const i of idx) {
    const d = [0, 1, 2].map(k => src[4 * i + k] - m[k]);
    for (let p = 0; p < 3; p++) for (let q = 0; q < 3; q++) C[p][q] += d[p] * d[q];
  }
  let v = [0.3, 0.59, 0.11];
  for (let it = 0; it < 50; it++) {
    const u = [0, 1, 2].map(p => C[p][0] * v[0] + C[p][1] * v[1] + C[p][2] * v[2]);
    const len = Math.hypot(...u) || 1;
    v = u.map(x => x / len);
  }
  v = v.map(Math.abs);
  const sum = v[0] + v[1] + v[2];
  return v.map(x => Math.round(100 * x / sum) / 100);
}

// A part's curve: [tone, slot, tone, slot, ...]. The ink slot sits at the darkest few percent;
// the ramp's slots, dark to light, share the rest in the proportions the idle sprite uses them
// (each at least a twentieth).
export function curveOf(values, part, counts) {
  const v = Float32Array.from(values).sort();
  const q = p => v[Math.min(v.length - 1, Math.max(0, Math.floor(p * (v.length - 1))))];
  const ramp = part.ramp;
  const used = ramp.map(s => counts[s] || 0);
  const total = used.reduce((a, b) => a + b, 0) || 1;
  let share = used.map(c => Math.max(0.05, c / total));
  const sum = share.reduce((a, b) => a + b, 0);
  share = share.map(s => s / sum);
  const inkShare = part.inkShare ?? 0.04;
  const curve = [];
  if (part.ink !== undefined && part.ink !== null) curve.push(Math.round(Math.min(q(inkShare / 2), 60)), part.ink);
  let acc = inkShare;
  ramp.forEach((s, k) => {
    const mid = acc + (1 - inkShare) * share[k] / 2;
    acc += (1 - inkShare) * share[k];
    curve.push(Math.round(q(mid)), s);
  });
  for (let t = 2; t < curve.length; t += 2) if (curve[t] <= curve[t - 2]) curve[t] = curve[t - 2] + 1;
  return curve;
}

// The map: for each pixel the two slots its tone lies between, the weight of the second, and
// its coverage. Returns the materials as the existing maps write them, for the JSON's record.
export function compileSeeded(src, w, map, counts) {
  const [left, top] = map.crop;
  const keys = grow(src, w, map.seeds, left, top, map.tune);
  if (map.regions?.length) {
    const shapes = regionShapes(map.regions);
    for (let i = 0; i < keys.length; i++) {
      if (src[4 * i + 3] <= 160) continue;
      const part = materialAt(shapes, keys[i], left + i % w + 0.5, top + Math.floor(i / w) + 0.5);
      keys[i] = part ?? keys[i];
    }
  }
  const byPart = {};
  for (let i = 0; i < keys.length; i++) if (keys[i]) (byPart[keys[i]] ??= []).push(i);
  const materials = {};
  for (const [key, part] of Object.entries(map.parts)) {
    const idx = byPart[key] || [];
    const weights = part.weights ?? weightsOf(src, idx.filter(i => {
      const y = 0.3 * src[4 * i] + 0.59 * src[4 * i + 1] + 0.11 * src[4 * i + 2];
      return y > 45 && y < 250 && src[4 * i + 3] > 250;
    }));
    const values = idx.map(i => tone(src, 4 * i, weights));
    const ink = part.ink === undefined ? map.ink : part.ink;
    materials[key] = [weights, part.curve ?? curveOf(values.length ? values : [0, 255], {...part, ink}, counts)];
  }
  const lut = Buffer.alloc(src.length);
  for (let i = 0; i < lut.length; i += 4) {
    const a = src[i + 3];
    if (a <= 160) continue;
    const key = keys[i / 4] ?? Object.keys(map.parts)[0];
    const [weights, curve] = materials[key];
    const value = tone(src, i, weights);
    let t = 2;
    while (t + 2 < curve.length && value > curve[t]) t += 2;
    if (curve.length === 2) { lut[i] = lut[i + 1] = curve[1]; lut[i + 2] = 0; }
    else {
      lut[i] = curve[t - 1];
      lut[i + 1] = curve[t + 1];
      lut[i + 2] = Math.round(255 * Math.min(1, Math.max(0, (value - curve[t - 2]) / (curve[t] - curve[t - 2]))));
    }
    lut[i + 3] = Math.round(255 * (a - 160) / 95);
  }
  return {lut, keys, materials};
}
