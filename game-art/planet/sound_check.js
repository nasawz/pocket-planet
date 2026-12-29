// 每个声音的长度、峰值、起止、频率分布；并导出 WAV 到参数给的文件夹
const { SETS, synth, RATE } = require('./sound.js'), fs = require('fs'); let bad = 0;
for (const s of SETS) for (const k of ['focus', 'rest', 'planet']) {
  const t = Date.now(), d = synth(s[k]), ms = Date.now() - t; let peak = 0, sum = 0, jump = 0; d.forEach((x, i) => { peak = Math.max(peak, Math.abs(x)); sum += x * x; if (i > d.length - 50) jump = Math.max(jump, Math.abs(x)); });
  let y = 0, px = 0, hi = 0; const a = Math.exp(-6.283 * 480 / RATE); for (const x of d) { y = a * (y + x - px); px = x; hi += y * y; } // 480 Hz 以上的比例：小喇叭放得出来的部分
  const ok = peak < 32700 && peak > 9000 && jump < 400 && d[0] == 0 | Math.abs(d[0]) < 14000 && hi / sum > .6; bad += !ok;
  console.log((s.name + ' ' + k).padEnd(12), (d.length / RATE).toFixed(1) + ' 秒', '峰值', (peak / 327.67).toFixed(0) + '%', '平均', (Math.sqrt(sum / d.length) / 327.67).toFixed(1) + '%', '小喇叭能放出', (hi / sum * 100).toFixed(0) + '%', ok ? '' : '  <-- 检查');
  if (process.argv[2]) { const h = Buffer.alloc(44); h.write('RIFF'); h.writeUInt32LE(36 + d.length * 2, 4); h.write('WAVEfmt ', 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22); h.writeUInt32LE(RATE, 24); h.writeUInt32LE(RATE * 2, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34); h.write('data', 36); h.writeUInt32LE(d.length * 2, 40); fs.writeFileSync(`${process.argv[2]}/${s.name}_${k}.wav`, Buffer.concat([h, Buffer.from(d.buffer)])); }
}
for (const k of require('./sound.js').KEYS) for (const n of ['move', 'page', 'enter', 'back', 'start', 'edge']) { const d = synth(k[n]); let p = 0; for (const x of d) p = Math.max(p, Math.abs(x)); const end = Math.abs(d[d.length - 1]); if (p > 32700 || end > 900) { bad++; console.log('检查', k.name, n, p, end); } }
console.log('按键音 18 个检查完'); process.exit(bad ? 1 : 0);
