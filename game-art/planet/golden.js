// 旧星球不许变样：第一代种子（小于 2^32）的指纹。node golden.js save 重新记录
const fs = require('fs'), path = require('path'), P = require('./planet.js'), F = path.join(__dirname, 'golden.json');
const sum = seed => { const p = P.planet(seed); let h = 7; for (const g of [1.5, 2.6, 4.4, 6]) P.render(p, 24, .2, g, (x, y, c) => { for (const ch of c + x + y) h = Math.imul(h, 31) + ch.charCodeAt(0) | 0; }); const { ring, moons, size, wonder, kind } = P.genes(seed); return [h, kind, wonder, JSON.stringify([ring, moons, size])].join('|'); };
const seeds = Array.from({ length: 60 }, (_, i) => Math.imul(i + 1, 2654435761) >>> 0), now = Object.fromEntries(seeds.map(s => [s, sum(s)]));
if (process.argv[2] == 'save') { fs.writeFileSync(F, JSON.stringify(now)); console.log('已记录', seeds.length); } else { const old = JSON.parse(fs.readFileSync(F)), bad = seeds.filter(s => old[s] != now[s]); console.log(bad.length ? '旧星球变样了: ' + bad.length : '旧星球 60 颗都没变'); process.exit(bad.length ? 1 : 0); }
