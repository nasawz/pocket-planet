// 番茄钟规则：只管状态、计时、存档，不管画面。以后照这个文件写成小鸿上的 main.lua。
const STEP = 25 * 60, FULL = STEP * 6, MIN_COUNT = 5 * 60, SAVE_EVERY = 5 * 60, HOLD = 1;
const DURS = [15, 25, 45, 50];
// 七条演化路线：岩石世界、气态、晶体、熔火、机械、碎裂、菌林。开头都像一块灰石头，长着长着才知道是什么。
const GOT = [['', '熔岩涌出来了', '海洋出现了', '陆地出现了', '云层飘起来了', '灯火亮起来了'], ['', '尘云里有光', '气体聚拢了', '条纹转起来了', '风暴成形了', '极光亮起来了'], ['', '裂缝透出光', '外壳结晶了', '晶体换了颜色', '薄雾升起来了', '晶体开始发光'],
  ['', '地面发烫了', '熔岩汇成海了', '黑石冷却了', '火山灰飘起来了', '火山全醒了'], ['', '第一块钢板到了', '钢板铺满了', '管道接通了', '天线立起来了', '全球通电了'],
  ['', '裂缝变深了', '地心露出来了', '断崖长草了', '云流进裂谷了', '崖边亮灯了'], ['', '小种子落下来了', '水洼连成湖了', '菌毯铺开了', '蘑菇撑开伞了', '蘑菇发光了']];
const STORY = [[['一块石头，等一点热'], ['地心醒了，裂缝发着光', '石头开始流动', '第一座火山点亮夜空'], ['第一场雨下了很久', '低处慢慢变成了海', '海面第一次映出星光'], ['潮水退了一步', '岸边长出一点颜色', '山第一次有了影子'], ['风学会了搬运云', '两极落下第一场雪', '云从海上走到山顶'], ['夜里有人点起了灯', '远处的灯连成了线', '有人抬头，数着星星']],
  [['一团灰，等一阵风'], ['中间比外面先亮', '灰尘开始互相靠近', '里面好像有什么'], ['它越转越圆', '没有地面，只有天空', '气体一层盖着一层'], ['每条风都有自己的路', '快的风追着慢的风', '颜色一圈圈分开了'], ['这场风会刮几百年', '风眼里很安静', '两朵风暴擦肩而过'], ['两极垂下光的帘子', '夜晚也有了颜色', '光在云顶上跳舞']],
  [['一块石头，藏着光'], ['光从裂缝里漏出来', '它安静地裂开了', '里面不是黑的'], ['冷却的声音很清脆', '每一面都不一样', '棱角一片片长出来'], ['两种颜色碰到一起', '光在里面转了弯', '新的一面朝向太阳'], ['雾从缝隙里走出来', '光变得软了一点', '清晨第一次有了样子'], ['天黑以后它更亮', '像是存了一天的光', '远处的船拿它认路']],
  [['一块石头，有点烫'], ['脚下传来闷闷的响声', '石头缝里冒着热气', '夜里也是亮的'], ['岛在火上慢慢漂', '海浪自己会发光', '这里没有冬天'], ['黑色的岸一点点变宽', '冷下来的地方很光滑', '火退了一小步'], ['灰落下来像一场雪', '天空换成了深色', '风里有火星'], ['一座接一座地回应', '山顶都点上了灯', '热闹得像过节']],
  [['一块石头，等着开工'], ['第一颗螺丝拧紧了', '脚手架搭了起来', '不知道是谁先来的'], ['脚步声变得清脆', '石头被盖在了下面', '接缝整整齐齐'], ['有什么在里面流动', '远处传来嗡嗡声', '每条线都有去处'], ['它在听很远的声音', '有人向宇宙问好', '等一个回信'], ['窗户一格一格亮了', '夜班开始了', '机器哼着小调']],
  [['一块石头，有道细纹'], ['它轻轻响了一声', '裂缝绕了半圈', '里面透出一点光'], ['碎块慢慢飘走了', '原来里面这么亮', '它没有散，还在转'], ['风带来了种子', '草探出头往下看', '断口也变得柔软'], ['云从崖边倒下去', '谷底很暖和', '雾在碎块之间散步'], ['有人在崖边住下了', '灯照着很深的地方', '他们搭了一座桥']],
  [['一块石头，有点潮'], ['小小的，闪着光', '风里有泥土的味道', '它们在找地方落脚'], ['雨水有了去处', '湖面漂着小种子', '空气湿湿的'], ['走上去软软的', '石头不见了', '地面在悄悄呼吸'], ['下雨也不怕了', '影子一圈挨着一圈', '有的比山还高'], ['不用点灯了', '夜里比白天热闹', '一朵亮了，一片都亮']]];
const pathOf = k => PATH[k];
const BADGES = [
  ['第一个番茄', '完成一次专注', s => s.count >= 1], ['第一颗星球', '养成一颗星球', s => s.done.length >= 1],
  ['一口气四个', '连续完成四次', s => s.best >= 4], ['土星同款', '养成带环的星球', s => s.done.some(p => genes(p.seed).ring)],
  ['四种风景', '集齐四种星球', s => new Set(s.done.map(p => kindOf(p.seed))).size >= 4], ['十小时', '累计专注 10 小时', s => s.secs >= 36000],
  ['五十小时', '累计专注 50 小时', s => s.secs >= 180000], ['一百小时', '累计专注 100 小时', s => s.secs >= 360000],
  ['小小星系', '养成十颗星球', s => s.done.length >= 10], ['天外来客', '遇到第一种奇观', (s, d) => d.slice(10).some(e => e.n)], ['见多识广', '遇到五种奇观', (s, d) => d.slice(10).filter(e => e.n).length >= 5], ['十类齐聚', '集齐十类星球', (s, d) => d.slice(0, 10).every(e => e.n)],
];
// 图鉴 20 格：前 10 格是种类，后 10 格是奇观。没遇到时只给线索
const CLUE = ['一半是水，一半是岸', '陆地只剩几座小岛', '很久没有下过雨', '帽子又大又白', '站不上去的星球', '每一面都会反光', '海是烫的', '不是自己长出来的', '裂开了，也还在转', '下雨天不用带伞',
  '天黑了，海还亮着', '两极挂着光的帘子', '一圈不够，再来一圈', '从里到外一个颜色', '跑得太快，落下了光', '从来不是一个人', '七种颜色都想要', '身边总有小石头', '有话想对你说', '谁说星球是圆的'];
const TABS = ['map', 'dex', 'badges'];
const PITY = 3; // 连着三颗没有新发现，下一颗一定有
const slots = seed => { const g = genes(seed); return g.wonder ? [g.kind, 9 + g.wonder] : [g.kind]; };
const NAME = [[...'青晚鹿雾白远星潮云月霜松暮静南石蓝半千初银夏听长'], [...'屿川岚汀原洲丘湾谷岭野林泉渡坡岛崖溪沙港']];
const nameOf = seed => { const r = rng(seed ^ 0xabcdef), a = Math.floor(r() * 24), b = (a + 1 + Math.floor(r() * 23)) % 24; return NAME[0][a] + (r() < .75 ? NAME[0][b] : '') + NAME[1][Math.floor(r() * 20)]; };

class Game {
  // store: { get() -> 字符串或空, set(字符串) }；rand: 0..1
  constructor(store, rand = Math.random) {
    this.store = store; this.rand = rand; let s = null;
    try { s = JSON.parse(store.get()); } catch (e) { }
    if (s && s.v == 1) { s.v = 2; s.now = { seed: s.now.seed }; s.done = s.done.map(p => ({ seed: p.seed, n: p.n })); } // 旧存档只留种子
    this.s = s && s.v == 2 ? s : { v: 2, grow: 0, here: 0, now: null, done: [], count: 0, secs: 0, streak: 0, best: 0, badges: [], dur: 1, bright: 4, run: null };
    if (!this.s.now) this.s.now = this.seed();
    this.queue = []; this.idle = 0; this.sel = this.dsel = this.bsel = 0; this.inside = false; this.from = 'map'; this.resumed = false;
    if (this.s.run) { this.left = this.s.run.left; this.dur = this.s.run.dur; this.resumed = true; this.go('paused'); } else this.go('home');
  }
  // 图鉴每格：n 养成几颗，first 最早是第几颗，fresh 是否最近一颗带来的
  get dex() {
    const done = this.s.done; if (this.dexAt == done && this.dexN == done.length) return this.dexList;
    const d = Array.from({ length: 20 }, () => ({ n: 0, first: -1 })); done.forEach((p, i) => { for (const k of slots(p.seed)) if (!d[k].n++) d[k].first = i; });
    this.dexAt = done; this.dexN = done.length; return this.dexList = d;
  }
  seed() { // 32 位随机种子；和上一颗同类就重掷，免得连着两颗差不多
    const n = this.s.done.length, last = n ? kindOf(this.s.done[n - 1].seed) : -1; let v;
    const d = this.dex, isNew = d.some(e => !e.n) && n - 1 - Math.max(...d.map(e => e.first)) >= PITY; let tries = 0;
    do v = GEN2 + 1 + Math.floor(this.rand() * 4294967294); while (kindOf(v) == last || (isNew && tries++ < 3000 && slots(v).every(k => d[k].n)));
    return { seed: v };
  }
  save() { this.since = 0; this.s.run = this.state == 'focus' || this.state == 'paused' ? { left: Math.ceil(this.left), dur: this.dur } : null; this.store.set(JSON.stringify(this.s)); }
  go(state) { this.state = state; this.idle = 0; }
  get listing() { return this.state == 'detail' || (this.inside && TABS.includes(this.state)); }
  get stage() { return Math.floor(this.s.grow / STEP); }
  get spent() { return this.dur - this.left; }
  // 画面上长到哪一步，0..6
  get shown() { const on = this.state == 'focus' || this.state == 'paused'; return Math.min(6, (this.s.grow + (on ? this.spent : 0)) / STEP); }
  // 背光 0..100
  light(t) {
    const full = 20 + this.s.bright * 20;
    if (this.state == 'focus' && this.idle > 10) return Math.round(full * .4);
    if (this.state == 'break' && this.idle > 10) return Math.round(full * .5);
    if (this.alarm) return Math.round(65 + 35 * Math.sin(t * 3));
    return full;
  }
  start() { this.dur = this.left = DURS[this.s.dur] * 60; this.resumed = false; this.go('focus'); this.save(); }
  earn(secs, whole) {
    const s = this.s, from = this.stage; this.queue = [];
    s.secs += secs; s.grow += secs;
    if (whole) { s.count++; s.here++; s.streak++; s.best = Math.max(s.best, s.streak); } else s.streak = 0;
    if (s.grow >= FULL) {
      s.done.push({ seed: s.now.seed, n: s.here }); s.grow -= FULL; s.here = 0; s.now = this.seed();
      const i = s.done.length - 1; this.queue.push({ type: 'planet', i, fresh: this.dex.some(e => e.first == i) });
    } else if (this.stage > from) this.queue.push({ type: 'stage', stage: this.stage, path: pathOf(kindOf(s.now.seed)), line: STORY[pathOf(kindOf(s.now.seed))][this.stage][s.now.seed % 3] });
    else this.queue.push({ type: 'grow', need: Math.ceil((STEP - s.grow % STEP) / 60) });
    BADGES.forEach((b, i) => { if (!s.badges.includes(i) && b[2](s, this.dex)) { s.badges.push(i); this.queue.push({ type: 'badge', i }); } });
  }
  finish() { this.left = 0; this.earn(this.dur, true); this.after = 'break'; this.alarm = true; this.go('news'); this.save(); }
  giveUp() {
    const got = Math.floor(this.spent); this.after = 'home';
    if (got >= MIN_COUNT) this.earn(got, false); else { this.s.streak = 0; this.queue = [{ type: 'short' }]; }
    this.go('news'); this.save();
  }
  rest() { this.dur = this.left = (this.s.streak % 4 == 0 ? 15 : 5) * 60; this.go('break'); }
  tick(dt, real = dt) { // dt: 计时秒数（试玩时可加速），real: 真实秒数
    this.idle += real;
    if (this.state == 'focus') { this.left -= dt; this.since += dt; if (this.left <= 0) this.finish(); else if (this.since >= SAVE_EVERY) this.save(); }
    else if (this.state == 'break') { this.left -= dt; if (this.left <= 0) { this.left = 0; this.alarm = true; this.go('rested'); } }
  }
  // key: '-' '+' 'm' 'hold'（长按 M） '--' '++'（按住音量键，翻页）
  press(key) { // beep：这次操作该配哪种按键音
    const look = () => JSON.stringify([this.state, this.inside, this.sel, this.dsel, this.bsel, this.queue.length, this.s.dur, this.s.bright]), st = this.state, inside = this.inside, was = look(), d = key[0] == '+' || key[0] == '-';
    this.act(key); const changed = look() != was;
    this.beep = d ? (st == 'news' || st == 'rested' ? null : !changed ? 'edge' : key.length == 2 ? 'page' : 'move')
      : this.state == 'focus' && st != 'paused' ? 'start' : !changed ? 'edge' : (key == 'hold' && st != 'home') || st == 'focus' || st == 'detail' || (st == 'badges' && inside) ? 'back' : 'enter';
  }
  act(key) {
    const s = this.s, d = key[0] == '+' ? 1 : key[0] == '-' ? -1 : 0, big = key == '++' || key == '--', st = this.state;
    if (big && !this.listing) return;
    this.idle = 0; this.alarm = false;
    if (st == 'home') { if (d) s.dur = Math.max(0, Math.min(DURS.length - 1, s.dur + d)); else if (key == 'm') this.start(); else { this.sel = Math.max(0, s.done.length - 1); this.inside = false; this.go('map'); } }
    else if (st == 'focus' || st == 'paused' || st == 'break') {
      if (d) s.bright = Math.max(0, Math.min(4, s.bright + d));
      else if (st == 'break') key == 'm' ? this.start() : this.go('home');
      else if (key == 'hold') this.giveUp();
      else { this.go(st == 'focus' ? 'paused' : 'focus'); this.save(); }
    }
    else if (st == 'news') { if (d) return; if (key == 'm') this.queue.shift(); else { this.queue = []; this.after = 'home'; } if (!this.queue.length) this.after == 'break' ? this.rest() : this.go('home'); }
    else if (st == 'rested') { if (!d) key == 'm' ? this.start() : this.go('home'); }
    else if (st == 'detail') { if (d) this.move(-d, big); else this.go(this.from); }
    else if (!this.inside) { // 站在标签上：音量键换标签，M 进去，长按 M 回首页
      if (d) this.go(TABS[(TABS.indexOf(st) - d + 3) % 3]); else if (key == 'hold') this.go('home'); else this.inside = st != 'map' || s.done.length > 0;
    }
    else if (d) this.move(-d, big); // 机身上加号在左、减号在右：调数值看加减，移动光标看左右
    else if (key == 'hold' || st == 'badges') this.inside = false;
    else if (st == 'map') { this.from = 'map'; this.go('detail'); }
    else if (this.dex[this.dsel].n) { this.sel = this.dex[this.dsel].first; this.from = 'dex'; this.go('detail'); }
  }
  // 按住音量键：第一次先退回按下时走的那一格，这样正好翻一页
  hold(k, first) { if (!this.listing) return; if (first) this.move(k == '+' ? 1 : -1, false); this.press(k + k); }
  // 走一格，或翻一页（到头就停在头上）
  move(d, big) {
    const [k, n, page] = { map: ['sel', this.s.done.length, 6], detail: ['sel', this.s.done.length, 6], dex: ['dsel', 20, 10], badges: ['bsel', BADGES.length, 4] }[this.state];
    this[k] = big ? Math.max(0, Math.min(n - 1, this[k] + d * page)) : (this[k] + d + n) % n;
  }
}
if (typeof module != 'undefined') module.exports = { Game, CLUE, slots, BADGES, STORY, GOT, DURS, STEP, FULL, HOLD, NAME, nameOf };
