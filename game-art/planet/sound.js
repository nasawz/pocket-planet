// 番茄钟提示音：全部现场合成，16 kHz、16 位、单声道，和语音芯片要的格式一致。以后照这个写成固件里的 C。
const RATE = 16000;
// 音色：每行一个泛音 [频率倍数, 音量, 衰减到 1/1000 的秒数]；attack 是起音毫秒；square 用方波
const VOICES = {
  bell: { attack: 2, p: [[1, 1, 2.2], [2, .45, 1.5], [2.76, .25, .9], [5.4, .08, .35]] },
  box: { attack: 1, p: [[1, 1, 1.1], [2, .22, .6], [3.01, .2, .35], [6.27, .06, .12]] },
  pixel: { attack: 1, square: true, p: [[1, .5, .5]] },
  wood: { attack: .4, p: [[1, 1, .11], [2.72, .4, .05], [5.1, .18, .025]] },
  bowl: { attack: 45, p: [[1, .8, 4], [1.004, .5, 4], [2.71, .3, 2.2], [5.15, .06, .9]] },
};
const N = { C5: 523.3, D5: 587.3, E5: 659.3, F5: 698.5, G5: 784, A5: 880, B5: 987.8, C6: 1046.5, D6: 1174.7, E6: 1318.5, F6: 1396.9, G6: 1568, A6: 1760, B6: 1975.5, C7: 2093 };
const S = (voice, len, ...notes) => ({ voice, len, notes: notes.map(([t, n, a = 1]) => [t, N[n], a]) }); // 每个音：[毫秒, 音名, 力度]
const SETS = [
  { name: '风铃', about: '清亮，余音长', focus: S('bell', 2600, [0, 'G5', .8], [260, 'C6', .9], [520, 'E6']), rest: S('bell', 1900, [0, 'E6', .8], [170, 'G6']), planet: S('bell', 3600, [0, 'C6', .8], [180, 'E6', .8], [360, 'G6', .9], [620, 'A6', .7], [800, 'G6', .8], [1080, 'C7', .9], [1080, 'E6', .6]) },
  { name: '八音盒', about: '短小可爱', focus: S('box', 1900, [0, 'E6'], [160, 'C6', .8], [320, 'D6', .8], [480, 'G5', .9], [800, 'C6']), rest: S('box', 1300, [0, 'G5', .8], [130, 'C6', .9], [260, 'E6']), planet: S('box', 3000, [0, 'C6'], [150, 'D6', .8], [300, 'E6', .9], [450, 'G6'], [750, 'E6', .8], [900, 'G6', .9], [1050, 'C7'], [1500, 'G6', .7], [1650, 'C7', .9]) },
  { name: '像素', about: '像老游戏机，最醒耳', focus: S('pixel', 1100, [0, 'C6'], [110, 'E6'], [220, 'G6'], [420, 'E6', .8], [530, 'G6']), rest: S('pixel', 700, [0, 'G5'], [90, 'C6'], [180, 'G6']), planet: S('pixel', 1900, [0, 'C6'], [100, 'C6'], [200, 'C6'], [300, 'E6'], [500, 'D6', .9], [600, 'E6', .9], [700, 'G6'], [950, 'C7'], [950, 'E6', .6]) },
  { name: '颂钵', about: '最柔和，慢慢响起来', focus: S('bowl', 3800, [0, 'C6'], [900, 'G5', .7]), rest: S('bowl', 2800, [0, 'G5', .8], [500, 'D6', .9]), planet: S('bowl', 4600, [0, 'C6', .8], [450, 'E6', .7], [900, 'G6', .8], [1500, 'C7', .6], [1500, 'C6', .7]) },
];
// 按键音：越常按的越短越轻。move 选择、page 翻页、enter 进去/继续、back 返回/暂停、start 开始专注、edge 按了没用
const KEYS = [
  { name: '风铃短音', about: '和提示音一家', loud: .34, move: S('bell', 120, [0, 'G6']), page: S('bell', 190, [0, 'G6'], [70, 'A6']), enter: S('bell', 260, [0, 'C6', .8], [75, 'G6']), back: S('bell', 260, [0, 'G6', .8], [75, 'C6']), start: S('bell', 520, [0, 'C6', .8], [90, 'E6', .9], [180, 'G6']), edge: S('bell', 130, [0, 'E5']) },
  { name: '轻敲', about: '像敲木头，最不打扰', loud: .5, move: S('wood', 100, [0, 'E6']), page: S('wood', 160, [0, 'E6'], [65, 'E6']), enter: S('wood', 190, [0, 'C6', .8], [70, 'G6']), back: S('wood', 190, [0, 'G6', .8], [70, 'C6']), start: S('wood', 300, [0, 'C6', .8], [80, 'E6', .9], [160, 'A6']), edge: S('wood', 110, [0, 'C5']) },
  { name: '像素', about: '老游戏机，反馈最明显', loud: .16, move: S('pixel', 100, [0, 'E6']), page: S('pixel', 150, [0, 'E6'], [55, 'G6']), enter: S('pixel', 180, [0, 'C6'], [60, 'G6']), back: S('pixel', 180, [0, 'G6'], [60, 'C6']), start: S('pixel', 330, [0, 'C6'], [70, 'E6'], [140, 'G6']), edge: S('pixel', 120, [0, 'C5']) },
];
// 返回 Int16Array。每个泛音只要一次加法转相位、一次乘法衰减，固件里算得动
function raw(sound) {
  const n = Math.round(sound.len / 1000 * RATE), out = new Float32Array(n), v = VOICES[sound.voice];
  for (const [ms, freq, amp] of sound.notes) for (const [ratio, a, dec] of v.p) {
    const from = Math.round(ms / 1000 * RATE), step = freq * ratio / RATE, fall = Math.exp(-6.9 / (dec * RATE)), up = v.attack / 1000 * RATE; if (step > .47) continue;
    let ph = 0, e = amp * a;
    for (let i = from; i < n; i++) { const k = i - from; out[i] += (v.square ? (ph < .5 ? 1 : -1) : Math.sin(ph * 6.283185)) * e * Math.min(1, k / up); ph += step; if (ph >= 1) ph -= 1; e *= fall; }
  }
  return out;
}
function gain(sound, out = raw(sound)) { let peak = 0; for (const x of out) peak = Math.max(peak, Math.abs(x)); return Math.round((VOICES[sound.voice].square ? .42 : .8) * 32767 / peak); }
function synth(sound) {
  const out = raw(sound), n = out.length;
  const g = gain(sound, out), tail = Math.min(RATE * .06, n / 3); return Int16Array.from(out, (x, i) => x * g * Math.min(1, (n - i) / tail)); // 结尾收干净，不留“啪”声
}
if (typeof module != 'undefined') module.exports = { KEYS, gain, RATE, VOICES, SETS, synth };
