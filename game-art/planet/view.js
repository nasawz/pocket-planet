// 番茄钟画面，全部画在 240×240 上。
const BG = '#0a0d18', GOLD = '#ffd27a', SOFT = '#c9d0de', DIM = '#59617c', HINT = '#8b93a6';
const stars = (() => { const r = rng(77); return Array.from({ length: 46 }, () => [r() * 120 | 0, r() * 120 | 0, r()]); })();
const cache = {}; function world(seed) { const k = seed; if (!cache[k]) { const ks = Object.keys(cache); if (ks.length > 160) delete cache[ks[0]]; cache[k] = planet(seed); } return cache[k]; }
function sky(c) { c.fillStyle = BG; c.fillRect(0, 0, 240, 240); for (const [x, y, b] of stars) { if (y > 82) continue; c.fillStyle = b > .85 ? '#cfd8ee' : b > .5 ? DIM : '#2b3147'; c.fillRect(x * 2, y * 2, 2, 2); } }
function ball(c, p, cx, cy, R, turn, grow, k = 2, L) { render(p, Math.max(3, Math.round(R * p.size)), turn, grow, (x, y, col) => { c.fillStyle = col; c.fillRect(cx + x * k, cy + y * k, k, k); }, L); }
function text(c, s, x, y, size, col, al = 'center') { c.font = `${size > 30 ? 600 : 500} ${size}px "PingFang SC","Microsoft YaHei",sans-serif`; c.textAlign = al; c.textBaseline = 'middle'; c.fillStyle = col; c.fillText(s, x, y); }
function ticks(c, cx, cy, r, n, on, col) { for (let i = 0; i < n; i++) { const a = i / n * 2 * Math.PI - Math.PI / 2; c.fillStyle = i < on ? col : '#2a3046'; c.fillRect(Math.round((cx + Math.cos(a) * r) / 2) * 2 - 2, Math.round((cy + Math.sin(a) * r) / 2) * 2 - 2, 4, 4); } }
function ringBand(c, cx, cy, a, b, slope, inner, gap, cols, front, k) { for (let y = -b; y <= b; y++) for (let x = -a; x <= a; x++) { const q = Math.hypot(x / a, y / b); if (q > 1 || q < inner || (y > 0) != front || Math.abs(q - gap) < .025) continue; c.fillStyle = cols[q > gap ? 0 : (x + y) & 1 ? 1 : 2]; c.fillRect(cx + x * k, cy + (y + Math.round(x * slope)) * k, k, k); } }
function ring(c, g, cx, cy, R, front, k = 2) { const o = g.ring; ringBand(c, cx, cy, Math.round(R * o.a), Math.max(2, Math.round(R * o.b)), o.slope, o.inner, o.gap, o.c, front, k); if (o.two) ringBand(c, cx, cy, Math.round(R * o.a * .92), Math.max(2, Math.round(R * o.b * .8)), -o.slope - (o.slope < 0 ? -.35 : .35), o.inner, o.gap, [...o.c].reverse(), front, k); }
function disc(c, cx, cy, R, cols, k = 2) { for (let y = -R; y < R; y++) for (let x = -R; x < R; x++) { const nx = (x + .5) / R, ny = (y + .5) / R, q = nx * nx + ny * ny; if (q > 1) continue; const s = (nx * -.55 + ny * -.5 + Math.sqrt(1 - q) * .67) * 3 + .4 + BAYER[(y & 3) * 4 + (x & 3)] * .8; c.fillStyle = cols[Math.max(0, Math.min(3, Math.floor(s)))]; c.fillRect(cx + x * k, cy + y * k, k, k); } }
const ROCK = ['#1d1f2c', '#434758', '#767b8c', '#aeb4c2'];
function orbit(c, cx, cy, a, r, slope, R, cols, front, k = 2) { a *= 2 * Math.PI; const z = Math.sin(a); if ((z > 0) != front) return; disc(c, Math.round((cx + Math.cos(a) * r) / 2) * 2, Math.round((cy + z * r * .28 + Math.cos(a) * r * slope) / 2) * 2, R, cols, k); }
// 奇观：星尾、星屑（碎裂星球的碎块也用它）、双子
function tail(c, g, cx, cy, R, t, k) { const r = rng(g.seed ^ 77); for (let i = 0; i < 90; i++) { const w = (r() * 2 - 1), v = (r() + t * (.12 + r() * .12)) % 1, x = Math.sqrt(1 - w * w) * R * .8 + v * R * 1.25, y = w * R * (.86 - v * .5) - x * .22; c.fillStyle = g.tail[Math.min(3, Math.floor(v * 3 + Math.abs(w)))]; const n = v < .35 ? 3 : v < .7 ? 2 : 1; c.fillRect(cx + Math.round(x) * k, cy + Math.round(y) * k, n * k, k); } }
function belt(c, g, cx, cy, R, t, front, k) { if (!g.belt) return; for (const [a, d, v, n, s] of g.belt) { const o = (a + t * v) * 6.2832, z = Math.sin(o); if ((z > 0) != front) continue; const w = Math.max(1, Math.round((n + 1) * R / 28)), x = Math.round(Math.cos(o) * d * R), y = Math.round(z * d * R * .26 + Math.cos(o) * d * R * g.beltSlope); c.fillStyle = g.c.rock[s]; c.fillRect(cx + x * k, cy + y * k, w * k, w * k); if (w > 1) { c.fillStyle = g.c.rock[0]; c.fillRect(cx + x * k, cy + (y + w - 1) * k, w * k, k); } } }
function twin(c, g, cx, cy, R, t, front, k) { if (!g.twin) return; const o = (g.twinAt + t / 45) * 6.2832, z = Math.sin(o); if ((z > 0) != front) return; ball(c, world(g.twin), Math.round((cx + Math.cos(o) * R * k * 1.36) / 2) * 2, Math.round((cy + z * R * k * .4 - Math.cos(o) * R * k * .16) / 2) * 2, Math.max(4, Math.round(R * .42)), t / 30, 6, k); }
// 养成的星球，带环和卫星
function whole(c, seed, cx, cy, R, t, k = 2) {
  const p = world(seed), Q = R * p.size, side = f => { for (const m of p.moons) orbit(c, cx, cy, m.at + t * m.v, Q * k * m.d, m.slope, Math.max(1, Math.round(R * m.r)), m.c, f, k); };
  if (p.tail) tail(c, p, cx, cy, Q, t, k); belt(c, p, cx, cy, Q, t, false, k); twin(c, p, cx, cy, R, t, false, k); side(false); if (p.ring) ring(c, p, cx, cy, Q, false, k); ball(c, p, cx, cy, R, t / 40, 6, k); if (p.ring) ring(c, p, cx, cy, Q, true, k); side(true); twin(c, p, cx, cy, R, t, true, k); belt(c, p, cx, cy, Q, t, true, k);
}
const TOMATO = ['...gg.g..', '..ggggg..', '.rrgggrr.', 'rwwrrrrrr', 'rwrrrrrrr', 'rrrrrrrrd', 'rrrrrrrrd', '.rrrrrdd.', '..rdddd..'], TC = { g: '#6fbf5a', r: '#e4572e', w: '#ffb59a', d: '#a83a22' };
function tomato(c, x, y, k) { TOMATO.forEach((r, j) => [...r].forEach((v, i) => { if (v != '.') { c.fillStyle = TC[v]; c.fillRect(x + (i - 4.5) * k, y + (j - 4.5) * k, k, k); } })); }
const ICON = (() => { const out = [], want = [0, 3, 4, 5]; for (let s = 1; out.length < 4; s++) if (kindOf(s) == want[out.length]) out.push(s); for (let s = 100; ; s++) { const g = genes(s); if (g.ring && !g.ring.two && Math.abs(g.ring.slope) > .2) { out.push(s); break; } } return out; })(); // 勋章图标用的几颗
const KICON = KINDS.map((_, k) => { let s = GEN2 + 40; while (kindOf(s) != k) s++; return s; }), WICON = [5, 7, 9, 10, 4].map(w => { let s = GEN2 + 40; while (genes(s).wonder != w) s++; return s; });
function badge(c, i, x, y, got, t, k = 1, on = false) {
  for (let v = -11; v < 11; v++) for (let u = -11; u < 11; u++) { const q = Math.hypot(u + .5, v + .5); if (q < 11) { c.fillStyle = q > 9.4 ? on ? '#ffffff' : (got ? GOLD : '#2a3046') : got ? '#1c2742' : '#121626'; c.fillRect(x + u * 2 * k, y + v * 2 * k, 2 * k, 2 * k); } }
  if (!got) return text(c, '?', x, y + 1, 20 * k, '#3d4560');
  if (i == 0) tomato(c, x, y, 3 * k); if (i == 1) ball(c, world(ICON[0]), x, y, 7 * k, t / 20, 4);
  if (i == 2) for (let j = 0; j < 4; j++) tomato(c, x + (j % 2 ? 7 : -7) * k, y + (j > 1 ? 7 : -7) * k, k);
  if (i == 3) { const p = world(ICON[4]); ring(c, p, x, y, 5 * k, false); ball(c, p, x, y, 5 * k, t / 20, 6); ring(c, p, x, y, 5 * k, true); }
  if (i == 4) ICON.slice(0, 4).forEach((n, j) => ball(c, world(n), x + (j % 2 ? 7 : -7) * k, y + (j > 1 ? 7 : -7) * k, 4 * k, t / 20, 4));
  if (i == 8) for (const [u, v, r, n] of [[0, -1, 5, 0], [-11, 6, 3, 1], [11, -8, 3, 2], [9, 9, 3, 3], [-9, -10, 2, 4]]) ball(c, world(ICON[n]), x + u * k, y + v * k, r * k, t / 20, 5, 1);
  if (i == 9) whole(c, WICON[0], x, y, 11 * k, t, 1); if (i == 10) WICON.slice(1).forEach((n, j) => ball(c, world(n), x + (j % 2 ? 7 : -7) * k, y + (j > 1 ? 7 : -7) * k, 7 * k, t / 20, 6, 1));
  if (i == 11) for (let j = 0; j < 10; j++) { const a = j / 10 * 6.283; ball(c, world(KICON[j]), Math.round(x + Math.sin(a) * 13 * k), Math.round(y - Math.cos(a) * 13 * k), 4 * k, t / 20, 5, 1); }
  if (i > 4 && i < 8) text(c, ['10', '50', '100'][i - 5], x, y + 1, (i == 7 ? 17 : 21) * k, GOLD);
}
const look = seed => { const g = genes(seed); return KINDS[g.kind] + (g.wonder ? ' · ' + WONDERS[g.wonder] : ''); };
// 顶部三个标签。站在标签上时亮黄色，进到里面后变白
function tabs(c, g, right) { ['星图', '图鉴', '勋章'].forEach((w, i) => { const on = TABS[i] == g.state; text(c, w, 12 + i * 48, 18, 18, on ? g.inside ? '#ffffff' : GOLD : DIM, 'left'); if (on) { c.fillStyle = g.inside ? DIM : GOLD; c.fillRect(12 + i * 48, 31, 36, 2); } }); text(c, g.inside ? right : g.state == 'map' && !g.s.done.length ? '' : '按 M 看', 230, 18, 18, HINT, 'right'); }
function corners(c, x, y, w, h) { c.fillStyle = GOLD; for (const [u, v] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) { c.fillRect(x + u * w - (u > 0 ? 8 : 0), y + v * h - (v > 0 ? 2 : 0), 8, 2); c.fillRect(x + u * w - (u > 0 ? 2 : 0), y + v * h - (v > 0 ? 8 : 0), 2, 8); } }
const hours = s => s < 3600 ? `${Math.floor(s / 60)} 分钟` : `${Math.floor(s / 360) / 10} 小时`;
function draw(c, g, t) {
  const s = g.s, now = world(s.now.seed), mins = Math.ceil(g.left / 60); sky(c);
  if (g.state == 'home') {
    ball(c, now, 120, 84, 36, t / 40, g.shown); ticks(c, 120, 84, 79, 6, g.stage, GOLD);
    text(c, String(DURS[s.dur]), 104, 189, 44, '#ffffff'); text(c, '分钟', 156, 195, 20, SOFT); text(c, '长按 M 看星图', 120, 226, 18, HINT);
    c.fillStyle = HINT; if (s.dur < 3) { c.fillRect(24, 189, 16, 2); c.fillRect(31, 182, 2, 16); } if (s.dur > 0) c.fillRect(200, 189, 16, 2);
  } else if (g.state == 'focus' || g.state == 'paused') {
    const off = g.state == 'paused'; ticks(c, 120, 104, 99, g.dur / 60, Math.floor(g.spent / 60), off ? DIM : '#7fe0c8');
    if (!off) g.turn = t; ball(c, now, 120, 104, 43, (g.turn || 0) / 40, g.shown);
    text(c, off ? (g.resumed ? `接着上次，还有 ${mins} 分` : `暂停，还有 ${mins} 分`) : `还有 ${mins} 分`, 120, 222, 20, off ? GOLD : SOFT);
  } else if (g.state == 'news') {
    const n = g.queue[0];
    if (n.type == 'planet') { const d = s.done[n.i]; whole(c, d.seed, 120, 92, 32, t); text(c, `${nameOf(d.seed)}，养成了`, 120, 184, 26, GOLD); text(c, `第 ${n.i + 1} 颗 · ${look(d.seed)}`, 120, 215, 18, SOFT); if (n.fresh) text(c, '图鉴新发现', 120, 14, 18, '#7fe0c8'); }
    else if (n.type == 'badge') { badge(c, n.i, 120, 88, true, t, 3); text(c, BADGES[n.i][0], 120, 188, 26, GOLD); text(c, BADGES[n.i][1], 120, 217, 18, SOFT); }
    else { ball(c, now, 120, 80, 36, t / 40, g.shown);
      const [a, b] = n.type == 'stage' ? [GOT[n.path][n.stage], n.line] : n.type == 'grow' ? ['又长大了一点', `再专注 ${n.need} 分钟有新变化`] : ['先休息一下也好', '不足 5 分钟，没有计入']; text(c, a, 120, 182, 26, n.type == 'short' ? SOFT : GOLD); text(c, b, 120, 214, 18, SOFT); }
  } else if (g.state == 'break') {
    const k = g.spent / g.dur; orbit(c, 120, 100, k, 96, -.28, 7, ROCK, false); ball(c, now, 120, 100, 32, t / 60, g.shown, 2, [.75, -.3, -.2]); orbit(c, 120, 100, k, 96, -.28, 7, ROCK, true); text(c, `休息 ${mins} 分`, 120, 214, 22, '#8fa3cf');
  } else if (g.state == 'rested') { ball(c, now, 120, 88, 36, t / 40, g.shown); text(c, '休息好了', 120, 186, 26, GOLD); text(c, '按 M 开始下一个', 120, 216, 18, SOFT); }
  else if (g.state == 'map') {
    const n = s.done.length, page = Math.floor(g.sel / 6); tabs(c, g, `${page + 1}/${Math.ceil(n / 6)}`);
    for (let i = 0; i < 6; i++) { const j = page * 6 + i, x = 44 + i % 3 * 76, y = 78 + (i > 2 ? 72 : 0); if (j < n) whole(c, s.done[j].seed, x, y, 10, t + j * 7); else ticks(c, x, y, 18, 12, 0); if (j == g.sel && g.inside) corners(c, x, y, 34, 32); }
    if (g.inside) { const d = s.done[g.sel]; text(c, `第 ${g.sel + 1} 颗 ${nameOf(d.seed)}`, 120, 203, 20, GOLD); text(c, look(d.seed), 120, 227, 18, SOFT); }
    else { text(c, n ? `${n} 颗星球 · ${s.count} 个番茄` : s.secs ? '第一颗还在长' : '第一颗星球在等你', 120, 203, 18, SOFT); if (s.secs) text(c, `累计专注 ${hours(s.secs)}`, 120, 227, 18, SOFT); }
  } else if (g.state == 'detail') { const d = s.done[g.sel]; whole(c, d.seed, 120, 92, 32, t); text(c, `第 ${g.sel + 1} 颗 ${nameOf(d.seed)}`, 120, 182, 26, GOLD); text(c, `${look(d.seed)} · ${d.n ? d.n + ' 个番茄' : '一点点养成'}`, 120, 214, 18, SOFT); }
  else if (g.state == 'badges') {
    tabs(c, g, `${s.badges.length}/${BADGES.length}`);
    BADGES.forEach((b, i) => { const x = 36 + i % 4 * 56, y = 64 + Math.floor(i / 4) * 46; badge(c, i, x, y, s.badges.includes(i), t, 1, g.inside && i == g.bsel); });
    if (!g.inside) return text(c, `已得到 ${s.badges.length} 枚勋章`, 120, 210, 20, SOFT);
    text(c, BADGES[g.bsel][0], 120, 201, 22, s.badges.includes(g.bsel) ? GOLD : SOFT); text(c, BADGES[g.bsel][1], 120, 226, 18, SOFT);
  } else if (g.state == 'dex') {
    const d = g.dex, pg = g.dsel > 9 ? 1 : 0, e = d[g.dsel], name = [...KINDS, ...WONDERS.slice(1)][g.dsel];
    tabs(c, g, `${pg + 1}/2`);
    for (let i = 0; i < 10; i++) { const j = pg * 10 + i, x = 28 + i % 5 * 46, y = 72 + (i > 4 ? 58 : 0), o = d[j];
      if (o.n) whole(c, s.done[o.first].seed, x, y, 13, t + i * 5, 1); else { ticks(c, x, y, 14, 10, 0); text(c, '?', x, y + 1, 20, '#3d4560'); }
      if (j == g.dsel && g.inside) corners(c, x, y, 22, 26); }
    if (!g.inside) { const f = (a, b) => d.slice(a, b).filter(v => v.n).length; text(c, `种类 ${f(0, 10)}/10 · 奇观 ${f(10, 20)}/10`, 120, 200, 20, SOFT); return; }
    text(c, e.n ? name : pg ? '还没遇到的奇观' : '还没遇到的种类', 120, 184, 24, e.n ? GOLD : SOFT); text(c, e.n ? `养成 ${e.n} 颗，最早是第 ${e.first + 1} 颗` : CLUE[g.dsel], 120, 213, 18, SOFT);
  }
}
