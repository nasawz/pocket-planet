// 像素星球：一个 32 位种子决定一切（种类、颜色、地形、云、环、卫星、奇观）。
// 种子加上 GEN2（第 33 位）是第二代：多了种类和奇观。第一代的种子照旧画法，养成的星球不会因为更新变样。
// genes(seed) 掷出特征 -> planet(seed) 算出三层球面贴图 -> render() 画成带明暗的圆盘。
const TW = 176, TH = 88;
function rng(seed) { let s = seed >>> 0 || 1; return () => { s = s + 0x6d2b79f5 >>> 0; let t = Math.imul(s ^ s >>> 15, s | 1); t ^= t + Math.imul(t ^ t >>> 7, t | 61); return ((t ^ t >>> 14) >>> 0) / 4294967296; }; }
function noise3(seed) {
  const h = (x, y, z) => { let n = Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(z, 2147483647) + Math.imul(seed, 1274126177) | 0; n = Math.imul(n ^ n >>> 13, 1274126177); return ((n ^ n >>> 16) >>> 0) / 4294967296; };
  const s = t => t * t * (3 - 2 * t), l = (a, b, t) => a + (b - a) * t;
  return (x, y, z) => { const i = Math.floor(x), j = Math.floor(y), k = Math.floor(z), u = s(x - i), v = s(y - j), w = s(z - k);
    return l(l(l(h(i, j, k), h(i + 1, j, k), u), l(h(i, j + 1, k), h(i + 1, j + 1, k), u), v), l(l(h(i, j, k + 1), h(i + 1, j, k + 1), u), l(h(i, j + 1, k + 1), h(i + 1, j + 1, k + 1), u), v), w); };
}
function sphere(f) { const out = new Float32Array(TW * TH); for (let y = 0; y < TH; y++) for (let x = 0; x < TW; x++) { const la = (y + .5) / TH * Math.PI, lo = x / TW * 2 * Math.PI, s = Math.sin(la); out[y * TW + x] = f(s * Math.cos(lo), Math.cos(la), s * Math.sin(lo)); } return out; }
function rank(a) { const s = Float32Array.from(a).sort(), n = s.length; return a.map(v => { let i = 0, j = n; while (i < j) { const m = i + j >> 1; s[m] < v ? i = m + 1 : j = m; } return i / n; }); } // 按面积拉平：海平面 0.6 就是 60% 的海
function fbm(n, oct) { return (x, y, z) => { let a = 0, g = .5; for (let o = 0; o < oct; o++, g /= 2) { a += g * n(x + 9, y + 9, z + 9); x *= 2; y *= 2; z *= 2; } return a; }; }

function hsl(h, s, l) { h = ((h % 360) + 360) % 360; const f = n => { const k = (n + h / 30) % 12; return Math.round(255 * (l - s * Math.min(l, 1 - l) * Math.max(-1, Math.min(k - 3, 9 - k, 1)))); }; return '#' + [f(0), f(8), f(4)].map(v => v.toString(16).padStart(2, '0')).join(''); }
const toward = (h, to, d) => { const a = ((to - h + 540) % 360) - 180; return h + Math.sign(a) * Math.min(Math.abs(a), d); };
// 四级色阶：暗部偏冷，亮部偏暖，这是像素画常用的调色办法
const ramp = (h, s, lo, hi) => [0, 1, 2, 3].map(i => hsl(i < 1 ? toward(h, 250, 26) : i < 2 ? toward(h, 250, 12) : i > 2 ? toward(h, 55, 14) : h, s * (i == 0 ? .8 : 1), lo + (hi - lo) * [0, .3, .64, 1][i]));

const GEN2 = 4294967296, KINDS = ['海陆', '深海', '荒漠', '冰原', '气态', '晶体', '熔火', '机械', '碎裂', '菌林'], WEIGHT = [[28, 13, 16, 13, 18, 12], [16, 9, 10, 9, 13, 9, 9, 8, 8, 9]];
const PATH = [0, 0, 0, 0, 1, 2, 3, 4, 5, 6], WONDERS = ['', '夜光海', '极光', '双环', '黄金', '星尾', '双子', '彩虹', '星屑', '爱心', '方块'], WONDER2 = [0, 3, 6, 4, 2.5, 3, 2.5, 2.5, 3, 2, 1.5]; // 第二代奇观的百分比
function kindOf(seed) { const w = WEIGHT[seed >= GEN2 ? 1 : 0]; let v = rng(seed)() * 100, k = 0; while (v >= w[k]) v -= w[k++]; return k; }
function genes(seed) {
  const kind = kindOf(seed), r = rng(seed ^ 0x5bd1e995), R = (a, b) => a + (b - a) * r(), pick = a => a[Math.floor(r() * a.length)], path = PATH[kind], g = { seed, kind, path }, gen2 = seed >= GEN2;
  const r2 = rng(seed ^ 0x2545f491), R2 = (a, b) => a + (b - a) * r2(); // 第二代新增的特征用另一串随机数，不打乱第一代
  g.tilt = R(-.55, .55); g.spin = pick([1, 1, -1]) * R(.7, 1.5); g.size = path == 1 ? R(.92, 1) : R(.8, 1);
  g.freq = R(1, 2.6); g.oct = pick([3, 4, 4, 5]); g.warp = r() < .55 ? R(.3, 1.6) : 0; g.shape = pick([0, 0, 1, 2]); g.stretch = r() < .25 ? R(1.8, 3.4) : 1; g.craters = r() < .6 ? Math.floor(R(4, 22)) : 0;
  g.sea = [R(.4, .66), R(.74, .9), R(.04, .2), R(.25, .6)][kind] ?? .5; g.cap = kind == 3 ? R(.45, .7) : r() < .7 ? R(.8, .95) : 2; g.cloud = [R(.1, .24), R(.13, .3), R(.09, .17), R(.12, .22), 0, R(.1, .18)][kind]; g.cstretch = R(1.2, 3.2); g.city = R(.25, .6);
  const w = r(); g.wonder = w < .06 ? (path == 0 && g.sea > .3 ? 1 : 2) : w < .12 ? 2 : w < .17 ? 3 : w < .2 ? 4 : 0;
  if (gen2) { let v = r2() * 100, k = 0; for (let j = 1; j < WONDER2.length && !k; j++) if ((v -= WONDER2[j]) < 0) k = j; g.wonder = k == 1 && (path || g.sea < .3) ? 2 : k == 10 && path == 5 ? 8 : k; }
  // 颜色：先掷海的色相，陆地离它至少 60 度，保证分得开；多数选相近色，少数选对比色。荒漠偏暖，冰原偏冷
  const gold = g.wonder == 4, ice = kind == 3, near = r() < .6, land = kind == 2 ? (r() < .85 ? R(2, 52) : r() * 360) : r() * 360, sea = ice ? R(165, 285) : land + pick([1, -1]) * (near ? R(60, 120) : R(120, 180)), hot = r() < .72 ? R(8, 38) : r() * 360, sat = near ? R(.38, .66) : R(.26, .5), rh = r() * 360;
  const H = h => gold ? 38 + (((h % 360) + 360) % 360) / 24 : h;
  g.c = { rock: ramp(H(rh), gold ? .4 : R(.05, .2), .12, R(.46, .6)), lava: [hsl(hot - 12, .75, .36), hsl(hot, .8, .52), hsl(hot + 18, .95, .64), hsl(hot + 30, 1, .8)],
    sea: ice ? ramp(H(sea), R(.3, .55), .2, .74) : ramp(H(sea), near ? R(.42, .7) : R(.32, .55), .11, R(.5, .68)), land: ice ? ramp(H(sea + R(-40, 40)), R(.12, .4), .34, .96) : ramp(H(land), sat, .15, R(.6, .74)),
    sand: ramp(H(land + R(-45, 45)), sat * .8, .24, .82), cloud: ramp(H(rh), gold ? .7 : R(.08, .35), .34, .97), light: hsl(gold ? 190 : pick([45, 45, 45, sea + 180, land + 180, 170]), .95, .76), glow: hsl(sea + 25, .95, .72), aurora: hsl(R(90, 320), .85, .7) };
  if (path == 1) { const b = r() * 360, spread = pick([25, 45, 80, 160]); g.bandsN = Math.floor(R(7, 17)); g.turb = R(.03, .16); g.c.gas = [0, 1, 2].map(i => ramp(H(b + spread * (i - 1)), R(.3, .7), .16 + .05 * i, R(.6, .88))); g.bands = Array.from({ length: g.bandsN }, () => [Math.floor(r() * 3), R(-.3, .26)]); g.storms = Array.from({ length: 3 + Math.floor(r() * 5) }, (_, i) => [i < 3 ? i * 2.1 + r() : r() * 6.283, R(-.6, .6), i % 3 ? R(.12, .22) : R(.22, .42)]); }
  if (path == 2) g.cells = Math.floor(R(45, 150));
  const ringy = (r() < [.22, .22, .3, .3, .5, .3, .2, .35, 0, .2][kind] && g.wonder < 5) || g.wonder == 3; g.ring = ringy ? { a: R(1.5, 1.78), b: R(.3, .56), slope: R(-.4, .4), inner: R(.66, .84), gap: R(.8, .95), c: ramp(H(r() < .5 ? rh : land), R(.15, .5), .3, .85).slice(1).reverse(), two: g.wonder == 3 } : null;
  g.moons = Array.from({ length: pick([0, 0, 0, 1, 1, 2, 3]) }, (_, i) => ({ r: R(.1, .24), d: R(1.4, 1.62) + (ringy ? .1 : 0), at: r(), v: R(.6, 1.4) / 26 * pick([1, -1]), slope: R(-.35, .35), c: ramp(r() * 360, R(.05, .4), .16, R(.6, .85)) }));
  g.night = gen2 ? .62 : .3; g.polar = gen2 ? [.64, .3, 1.2] : [.76, .14, .75]; // 灯光能照到多亮的地方；极光的位置、宽度
  if (gen2) { g.city = R2(.5, .85); if (kind == 2) g.cloud = R2(.14, .22); if (path == 1) g.storms = g.storms.map(([a, b, q]) => [a, b, q * 1.35]); }
  if (gen2 && gold) g.c.lava = [hsl(30, .75, .34), hsl(38, .85, .5), hsl(46, .95, .62), hsl(52, 1, .82)];
  if (path > 2) second(g, r2, R2, H, land);
  if (g.wonder == 6) { g.twin = GEN2 + Math.floor(r2() * 4294967295); g.twinAt = r2(); g.moons = []; }
  if (g.wonder == 7) { const h = r2() * 360; g.rain = Array.from({ length: 7 }, (_, i) => ramp(h + i * 51.4, .6, .16, .74)); }
  if (g.wonder == 8 || path == 5) { const n = path == 5 ? 16 : 90; g.belt = Array.from({ length: n }, () => [r2(), R2(1.2, 1.75), R2(.8, 1.2) / 30, Math.floor(r2() * r2() * (path == 5 ? 4 : 2)), Math.floor(r2() * 3) + 1]); g.beltSlope = R2(-.35, .35); g.ring = null; }
  if (g.wonder == 9) g.c.heart = ramp(r2() < .7 ? R2(330, 355) : land + 180, .78, .3, .82);
  if (g.wonder == 5) { const h = r2() * 360; g.tail = [hsl(h, .7, .85), hsl(h + 15, .75, .62), hsl(h + 30, .65, .38), hsl(h + 40, .5, .2)]; g.ring = null; g.moons = []; }
  return g;
}
// 熔火、机械、碎裂、菌林
function second(g, r, R, H, land) {
  const c = g.c, h = r() * 360, k = g.path; g.cloud = 0;
  if (k == 3) { g.freq = R(.8, 1.3); g.oct = 3; g.warp *= .6; g.sea = R(.34, .58); g.cloud = R(.1, .2); g.cap = 2; c.land = ramp(H(h), R(.05, .3), .06, R(.28, .4)); c.cloud = ramp(H(h + 40), R(.05, .3), .14, .62); c.rock = ramp(H(h), R(.05, .15), .1, .46); g.shape = 1; }
  if (k == 4) { const a = R(.04, .2); g.rows = Math.floor(R(8, 15)); g.sea = 0; c.sea = ramp(H(h), a, .1, R(.6, .76)); c.land = ramp(H(h + R(-30, 30)), a + .06, .07, R(.42, .54)); c.sand = ramp(H(h + 180), R(.45, .75), .16, .7); g.dish = Array.from({ length: 5 + Math.floor(r() * 4) }, (_, i) => [i * 2.4 + r(), R(-.65, .65), R(.24, .42)]); }
  if (k == 5) { g.cells = Math.floor(R(26, 60)); g.gone = R(.3, .46); g.cloud = R(.15, .22); g.craters = 0; }
  if (k == 6) { g.sea = R(.22, .5); g.cap = 2; g.caps = Math.floor(R(36, 90)); g.capR = R(.8, 1.3); c.sand = ramp(H(land + R(100, 260)), R(.5, .8), .2, R(.62, .8)); c.cloud = ramp(H(land), .2, .5, .97); }
}
function planet(seed) {
  const g = genes(seed), n = noise3(seed | 1), n2 = noise3(seed + 77 | 1), r = rng(seed ^ 0x1234567), f = fbm(n, g.oct), f2 = fbm(n2, 2), p = { ...g };
  const pt = () => { const z = r() * 2 - 1, a = r() * 6.283, s = Math.sqrt(1 - z * z); return [s * Math.cos(a), z, s * Math.sin(a)]; }, holes = Array.from({ length: g.craters }, () => [...pt(), .1 + r() * r() * .32]);
  p.d = rank(sphere((x, y, z) => fbm(n2, 2)(x * 6, y * 6, z * 6)));
  p.cl = rank(sphere((x, y, z) => fbm(n2, 3)(x * 1.9 + 30, y * 1.9 * g.cstretch, z * 1.9)));
  if (g.path != 1 && g.path != 2 && g.path != 4 && g.path != 5) p.h = rank(sphere((x, y, z) => {
    const w = g.warp ? (f2(x * 1.7, y * 1.7, z * 1.7) - .37) * g.warp * 2 : 0; let v = f(x * g.freq + w, y * g.freq * g.stretch + w, z * g.freq - w);
    if (g.shape == 1) v = 1 - Math.abs(v - .47) * 2; if (g.shape == 2) v = v * .75 + Math.abs(v - .47) * .9;
    for (const [a, b, c, q] of holes) { const d = Math.hypot(x - a, y - b, z - c) / q; if (d < 1.15) v += d < .85 ? -.13 * (1 - d * d * .7) : .06; } return v; }));
  if (g.path == 1) { p.h = sphere((x, y, z) => { const w = (f2(x * 2.2, y * 5, z * 2.2) - .37) * g.turb * 2.4; return Math.max(0, Math.min(.999, Math.acos(Math.max(-1, Math.min(1, y))) / Math.PI + w)); });
    p.st = sphere((x, y, z) => { let m = 9; for (const [a, b, q] of g.storms) { const s = Math.sqrt(1 - b * b), u = Math.hypot(x - s * Math.cos(a), (y - b) * 1.7, z - s * Math.sin(a)) / q; m = Math.min(m, u); } return m; }); }
  if (g.path == 2 || g.path == 5) { const cs = Array.from({ length: g.cells }, () => [...pt(), r()]); p.e = new Float32Array(TW * TH); let i = 0; p.h = sphere((x, y, z) => { let a = 9, b = 9, v = 0; for (const c of cs) { const d = Math.hypot(x - c[0], y - c[1], z - c[2]); if (d < a) { b = a; a = d; v = c[3]; } else if (d < b) b = d; } p.e[i++] = (b - a) * Math.sqrt(g.cells); return v; }); }
  if (g.path == 5) p.a = rank(sphere((x, y, z) => f(x * g.freq, y * g.freq, z * g.freq)));
  if (g.path == 4) { p.h = new Float32Array(TW * TH); p.e = new Float32Array(TW * TH); // 一圈圈钢板：h 是每块的随机数，e 为 0 是接缝
    for (let y = 0; y < TH; y++) { const q = y / TH * g.rows, row = Math.floor(q), n = Math.max(3, Math.round(g.rows * 2 * Math.sin((row + .5) / g.rows * Math.PI))), off = rng(row * 91 + seed)(); for (let x = 0; x < TW; x++) { const o = ((x / TW + off) % 1) * n, i = y * TW + x; p.h[i] = rng(row * 131 + Math.floor(o) * 17 + (seed ^ 99))(); p.e[i] = o % 1 * TW / n < 1 || q % 1 * TH / g.rows < 1 ? 0 : 1; } } }
  const near = cs => sphere((x, y, z) => { let m = 9; for (const c of cs) m = Math.min(m, Math.hypot(x - c[0], y - c[1], z - c[2]) / c[3]); return m; });
  if (g.path == 4) p.st = near(g.dish.map(([a, b, q]) => { const s = Math.sqrt(1 - b * b); return [s * Math.cos(a), b, s * Math.sin(a), q]; }));
  if (g.path == 6) p.st = near(Array.from({ length: g.caps }, () => [...pt(), (.1 + r() * .16) * g.capR]).filter(([x, y, z]) => p.h[Math.min(TH - 1, Math.floor(Math.acos(y) / Math.PI * TH)) * TW + Math.floor((Math.atan2(z, x) / 6.2832 + 1) % 1 * TW)] > g.sea + .04));
  return p;
}
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5].map(v => (v + .5) / 16 - .5);
// grow 0..6：整数是阶段，小数是正在变化的进度。返回 [色阶, 明暗修正, 是否自发光]
function material(p, i, y, grow) {
  const h = p.h[i], d = p.d[i], g = k => Math.max(0, Math.min(1, grow - k)), c = p.c, lat = Math.abs(y / TH - .5) * 2;
  if (p.path == 0) {
    const sea = p.sea * g(1), lava = .11 * g(0) * (1 - g(1)), cap = lat + (d - .5) * .12;
    if (cap > p.cap + (1 - g(2)) * 2 && h >= sea * .6) return [c.cloud, -.1];
    if (h < sea) return [c.sea, h > sea - .09 ? .22 : h < sea - .3 ? -.22 : 0, 0, 1];
    if (Math.abs(h - .45) < lava || Math.abs(h - .82) < lava * .45) return [c.lava, d * .5, 1];
    if (d < g(2) * 1.05) return h < sea + .06 ? [c.sand, 0, 0, 2] : [c.land, (h - .5 - p.sea / 2) * .9 + (d - .5) * .25, 0, 2];
    return [c.rock, (h - .5) * .5 + (d < .16 ? -.3 : 0)];
  }
  if (p.path == 1) {
    if (p.st[i] < g(3)) { const q = p.st[i] / g(3); return [q > .8 ? c.gas[0] : c.cloud, q > .8 ? -.3 : q < .4 ? .1 : -.15]; }
    const b = p.bands[Math.floor(p.h[i] * p.bandsN)];
    if (d < g(1) * 1.05) return p.cl[i] < g(2) * 1.05 ? [c.gas[b[0]], b[1] + (d - .5) * .12] : [c.gas[1], (d - .5) * .15];
    if (d > 1 - .3 * g(0)) return [c.lava, (d - .7) * 1.2, 1];
    return [c.rock, (p.cl[i] - .5) * .7];
  }
  if (p.path == 3) { // 熔火
    if (h < p.sea * g(1)) return [c.lava, (d - .5) * .5 + (h < p.sea * .45 ? .16 : -.1), 1, 5];
    if (d > 1 - .3 * g(0) * (1 - g(2))) return [c.lava, (d - .75) * 1.2, 1];
    if (g(4) && h > .93 - .05 * g(4) && d > .35) return [c.lava, .3, 1];
    return d < g(2) * 1.05 ? [c.land, (h - .7) * .7 + (d - .5) * .3] : [c.rock, (h - .5) * .5];
  }
  if (p.path == 4) { // 机械
    const q = p.st[i] / Math.max(.01, g(3)); if (q < 1) return q > .84 ? [c.sand, .2] : q > .62 ? [c.land, -.25] : q < .16 ? [c.sand, .4, 0, 4] : [c.sea, .12 - q * .4];
    if (h >= .22 * g(0) + .83 * g(1)) return [c.rock, (p.cl[i] - .5) * .6 + (d < .16 ? -.25 : 0)];
    if (!p.e[i]) return h * 7 % 1 < .5 * g(2) ? [c.sand, .1, 0, 6] : [c.land, -.3];
    return [h * 11 % 1 < .6 ? c.sea : c.land, (h * 23 % 1 - .5) * .36, 0, h * 13 % 1 < .55 ? 4 : 0];
  }
  if (p.path == 5) { // 碎裂：h 小的碎块飞走了，露出地心
    const a = p.a[i], w = p.e[i]; if (h < p.gone * g(1)) return null; if (w < .2 * g(0) * (1 - .45 * g(1))) return [c.lava, .3 - w, 1];
    if (d < g(2) * 1.05) return a < .22 ? [c.sand, 0, 0, 2] : [c.land, (a - .7) * .6 + (h - .6) * .3, 0, 2];
    return [c.rock, (a - .5) * .5 + (h - .5) * .3];
  }
  if (p.path == 6) { // 菌林
    const q = p.st[i] / Math.max(.01, g(3)); if (q < 1) return d > .84 && q < .7 ? [c.cloud, .1, 0, 7] : [c.sand, q > .78 ? -.34 : .2 - q * .3, 0, 7];
    if (h < p.sea * g(1)) return [c.sea, h > p.sea - .07 ? .22 : 0, 0, 1];
    if (d < g(2) * 1.05) return [c.land, (h - .6) * .5 + (d < .2 ? -.28 : 0)];
    return d > 1 - .22 * g(0) ? [c.sand, .2, 1] : [c.rock, (h - .5) * .5];
  }
  const e = p.e[i];
  if (h < g(1) * 1.05) { const lit = h < .5 * g(2) ? c.land : c.sea; return [lit, (h * 7 % 1 - .5) * .5 + (e < .12 ? .32 : 0), 0, h * 13 % 1 < .3 ? 3 : 0]; }
  if (e < .2 * g(0)) return [c.lava, .3 - e, 1];
  return [c.rock, (p.cl[i] - .5) * .5 + (h - .5) * .25];
}
function render(p, R, turn, grow, put, L = [-.55, -.5, .67]) {
  const cloud = Math.max(0, Math.min(1, grow - 3)) * p.cloud, lit = Math.max(0, Math.min(1, grow - 4)), full = grow >= 6, ct = Math.cos(p.tilt), st = Math.sin(p.tilt); turn *= p.spin;
  const box = p.wonder == 10 && cube(turn, ct, st, L);
  for (let y = -R; y < R; y++) for (let x = -R; x < R; x++) {
    const nx = (x + .5) / R, ny = (y + .5) / R, q = nx * nx + ny * ny; if (q > 1) continue;
    let nz = Math.sqrt(1 - q), rx = nx * ct + ny * st, ry = ny * ct - nx * st, dl = nx * L[0] + ny * L[1] + nz * L[2], move = turn;
    if (box) { const o = box(nx, ny); if (!o) continue; [rx, ry, nz, dl] = o; move = 0; }
    const v = 1 - Math.acos(Math.max(-1, Math.min(1, ry))) / Math.PI, ty = Math.min(TH - 1, Math.floor(v * TH)), u = Math.atan2(rx, nz) / (2 * Math.PI);
    const at = s => ty * TW + ((Math.floor((u + s) * TW) % TW) + TW) % TW, i = at(move), b = BAYER[(y & 3) * 4 + (x & 3)], mat = material(p, i, ty, grow);
    if (!mat) { if (q < .38) put(x, y, p.c.lava[Math.max(0, Math.min(3, Math.floor(1.5 + dl * 1.1 + (p.d[i] - .5) * 1.6 + b * .8)))]); else if (q < .8) put(x, y, q < .46 ? p.c.lava[0] : p.c.rock[0]); continue; }
    let [m, add, glow, what] = mat;
    if (full && p.wonder == 7 && what != 1 && m != p.c.cloud && !glow) m = p.rain[Math.floor((ty / TH + (p.d[i] - .5) * .05) * 9.99) % 7];
    const heart = full && p.wonder == 9 && inHeart(i % TW, ty); if (heart) { m = p.c.heart; add = heart; glow = 0; what = 0; }
    let s = dl * 3 + .35 + add * 2.4 + b * .9;
    if (cloud && !heart && p.cl[at(move * 1.7)] > 1 - cloud) { m = p.c.cloud; s = dl * 3 + .9 + b * .9; glow = what = 0; }
    if (glow) s = 1.1 + add * 3 + dl + b;
    let c = m[Math.max(0, Math.min(3, Math.floor(s)))];
    if (lit && what == 2 && dl < p.night && (x ^ y) % 2 == 0 && p.d[i] > 1 - lit * p.city) c = p.c.light;
    if (lit && what == 3 && dl < p.night + .1 && (x ^ y) % 2 == 0 && b < lit - .5) c = p.c.light;
    if (lit && what == 4 && dl < .62 && (i % TW) % 3 == 0 && ty % 2 == 0 && b < lit - .5) c = p.c.light;
    if (lit && what == 6 && dl < .6 && b < lit - .5) c = p.c.light;
    if (lit && what == 7 && dl < .35 && b < lit - .5) c = p.c.sand[(x ^ y) & 1 ? 3 : 2];
    if (full && p.wonder == 1 && what == 1 && dl < .25 && p.d[i] > .45 + b * .5) c = p.c.glow;
    if ((p.path == 1 && lit) || (full && p.wonder == 2)) { const k = Math.abs(v - .5) * 2 + (p.d[i] - .5) * .1; if (k > p.polar[0] && k < p.polar[0] + p.polar[1] * (full ? 1 : lit) && b < .12 && dl < p.polar[2]) c = p.c.aurora; }
    put(x, y, c);
  }
}
// 爱心：贴图上固定的一处，大约三分之一个球面宽
function inHeart(tx, ty) { const la = (.5 - (ty + .5) / TH) * Math.PI, X = (tx / TW - .25) * 6.2832 * Math.cos(la) / .62, Y = la / .62 + .12, k = (X * X + Y * Y - 1) ** 3 - X * X * Y * Y * Y; return k < 0 ? k > -.12 ? -.12 : .14 : 0; }
// 方块星球：视线和转动的立方体求交，命中点再当作球面方向去查贴图
function cube(turn, ct, st, L) {
  const a = turn * 6.2832, ca = Math.cos(a), sa = Math.sin(a), cp = Math.cos(.55), sp = Math.sin(.55), S = .6;
  const M = (x, y, z) => { const X = x * ct + y * st, Y = y * ct - x * st, y2 = Y * cp - z * sp, z2 = Y * sp + z * cp; return [X * ca + z2 * sa, y2, z2 * ca - X * sa]; }, D = M(0, 0, -1), l = M(...L);
  return (nx, ny) => { const o = M(nx, ny, 0); let near = -9, far = 9, ax = 0; for (let i = 0; i < 3; i++) { if (Math.abs(D[i]) < 1e-6) { if (Math.abs(o[i]) > S) return null; continue; } const t1 = (-Math.sign(D[i]) * S - o[i]) / D[i], t2 = (Math.sign(D[i]) * S - o[i]) / D[i]; if (t1 > near) { near = t1; ax = i; } far = Math.min(far, t2); }
    if (near > far) return null; const P = o.map((v, i) => v + D[i] * near), n = Math.hypot(...P); return [P[0] / n, P[1] / n, P[2] / n, -Math.sign(D[ax]) * l[ax]]; };
}
const STAGES = ['一', '二', '三', '四', '五', '六', '圆满'];
if (typeof module != 'undefined') module.exports = { GEN2, planet, genes, kindOf, render, KINDS, WONDERS, rng };
