-- 由 game-art/planet/make_lua.js 生成，请改 device.lua 和 game.js
local GOT = "熔岩涌出来了|海洋出现了|陆地出现了|云层飘起来了|灯火亮起来了|尘云里有光|气体聚拢了|条纹转起来了|风暴成形了|极光亮起来了|裂缝透出光|外壳结晶了|晶体换了颜色|薄雾升起来了|晶体开始发光|地面发烫了|熔岩汇成海了|黑石冷却了|火山灰飘起来了|火山全醒了|第一块钢板到了|钢板铺满了|管道接通了|天线立起来了|全球通电了|裂缝变深了|地心露出来了|断崖长草了|云流进裂谷了|崖边亮灯了|小种子落下来了|水洼连成湖了|菌毯铺开了|蘑菇撑开伞了|蘑菇发光了"
local STORY = "地心醒了，裂缝发着光|石头开始流动|第一座火山点亮夜空|第一场雨下了很久|低处慢慢变成了海|海面第一次映出星光|潮水退了一步|岸边长出一点颜色|山第一次有了影子|风学会了搬运云|两极落下第一场雪|云从海上走到山顶|夜里有人点起了灯|远处的灯连成了线|有人抬头，数着星星|中间比外面先亮|灰尘开始互相靠近|里面好像有什么|它越转越圆|没有地面，只有天空|气体一层盖着一层|每条风都有自己的路|快的风追着慢的风|颜色一圈圈分开了|这场风会刮几百年|风眼里很安静|两朵风暴擦肩而过|两极垂下光的帘子|夜晚也有了颜色|光在云顶上跳舞|光从裂缝里漏出来|它安静地裂开了|里面不是黑的|冷却的声音很清脆|每一面都不一样|棱角一片片长出来|两种颜色碰到一起|光在里面转了弯|新的一面朝向太阳|雾从缝隙里走出来|光变得软了一点|清晨第一次有了样子|天黑以后它更亮|像是存了一天的光|远处的船拿它认路|脚下传来闷闷的响声|石头缝里冒着热气|夜里也是亮的|岛在火上慢慢漂|海浪自己会发光|这里没有冬天|黑色的岸一点点变宽|冷下来的地方很光滑|火退了一小步|灰落下来像一场雪|天空换成了深色|风里有火星|一座接一座地回应|山顶都点上了灯|热闹得像过节|第一颗螺丝拧紧了|脚手架搭了起来|不知道是谁先来的|脚步声变得清脆|石头被盖在了下面|接缝整整齐齐|有什么在里面流动|远处传来嗡嗡声|每条线都有去处|它在听很远的声音|有人向宇宙问好|等一个回信|窗户一格一格亮了|夜班开始了|机器哼着小调|它轻轻响了一声|裂缝绕了半圈|里面透出一点光|碎块慢慢飘走了|原来里面这么亮|它没有散，还在转|风带来了种子|草探出头往下看|断口也变得柔软|云从崖边倒下去|谷底很暖和|雾在碎块之间散步|有人在崖边住下了|灯照着很深的地方|他们搭了一座桥|小小的，闪着光|风里有泥土的味道|它们在找地方落脚|雨水有了去处|湖面漂着小种子|空气湿湿的|走上去软软的|石头不见了|地面在悄悄呼吸|下雨也不怕了|影子一圈挨着一圈|有的比山还高|不用点灯了|夜里比白天热闹|一朵亮了，一片都亮"
local BADGES = {{"第一个番茄","完成一次专注"},{"第一颗星球","养成一颗星球"},{"一口气四个","连续完成四次"},{"土星同款","养成带环的星球"},{"四种风景","集齐四种星球"},{"十小时","累计专注 10 小时"},{"五十小时","累计专注 50 小时"},{"一百小时","累计专注 100 小时"},{"小小星系","养成十颗星球"},{"天外来客","遇到第一种奇观"},{"见多识广","遇到五种奇观"},{"十类齐聚","集齐十类星球"}}
local CLUE = {"一半是水，一半是岸","陆地只剩几座小岛","很久没有下过雨","帽子又大又白","站不上去的星球","每一面都会反光","海是烫的","不是自己长出来的","裂开了，也还在转","下雨天不用带伞","天黑了，海还亮着","两极挂着光的帘子","一圈不够，再来一圈","从里到外一个颜色","跑得太快，落下了光","从来不是一个人","七种颜色都想要","身边总有小石头","有话想对你说","谁说星球是圆的"}
local NAMES = {"海陆","深海","荒漠","冰原","气态","晶体","熔火","机械","碎裂","菌林","夜光海","极光","双环","黄金","星尾","双子","彩虹","星屑","爱心","方块"}
local KIND_ICON = {45,52,54,59,55,40,62,69,41,67}
local WONDER_ICON = {106,133,60,63,70}
local RING_ICON = 46
local CHIME_FOCUS = {2600,14205,{0,784,80,260,1047,90,520,1319,100}}
local CHIME_REST = {1900,13582,{0,1319,80,170,1568,100}}
local CHIME_PLANET = {3600,10985,{0,1047,80,180,1319,80,360,1568,90,620,1760,70,800,1568,80,1080,2093,90,1080,1319,60}}
local KEY_MOVE = {100,9728,{0,1319,100}}
local KEY_PAGE = {160,9728,{0,1319,100,65,1319,100}}
local KEY_ENTER = {190,10457,{0,1047,80,70,1568,100}}
local KEY_BACK = {190,10405,{0,1568,80,70,1047,100}}
local KEY_START = {300,10224,{0,1047,80,80,1319,90,160,1760,100}}
local KEY_EDGE = {110,10909,{0,523,100}}
local STARS = "\102\010\002\116\026\002\118\164\003\012\030\003\098\120\001\012\068\003\032\048\003\114\144\003\062\142\003\170\106\002\140\094\003\072\134\003\222\030\001\090\064\002\202\098\003\136\070\002\088\098\003\112\150\002\192\122\002\124\084\003\146\144\003\108\016\003\008\096\003\104\058\003\148\012\003\194\162\002\142\076\002\008\096\003\196\112\003\158\086\003\050\022\003\196\144\002\054\002\003\046\112\002\130\114\003\220\054\003"
-- 设备里只有一份存档，两个番茄钟共用：一段接一段，各带自己的标签。各改各的，对方那段原样带上。
-- 两种格式的开头；最后两字节都是“后面有几条”。改格式只改这里，长度由程序自己算
local PL_HEAD, CK_HEAD = "<c3BBI2Bi4I4I4I2I2I2I2BI2", "<c3BBI2I4I2I2I2BI2I2BBBI2"
local PART = { PL1 = { string.packsize(PL_HEAD), 5 }, CK1 = { string.packsize(CK_HEAD), 2 } } -- 开头多长、每条几字节
local function blocks(s) -- 返回 { PL1 = 星球那段, CK1 = 鸡窝那段 }
  local out, p = {}, 1
  while p + 2 <= #s do
    local tag = s:sub(p, p + 2)
    local o = PART[tag]
    if not o or p + o[1] - 1 > #s then break end
    local n = o[1] + string.unpack("<I2", s, p + o[1] - 2) * o[2]
    if p + n - 1 > #s then break end
    out[tag] = s:sub(p, p + n - 1)
    p = p + n
  end
  return out
end
local function save_both(mine, other) -- 实在放不下时宁可不存，也不丢对方的
  local s = mine .. (other or "")
  return #s <= 4080 and save(s)
end

-- 息屏和电量，两个番茄钟共用。屏幕黑着时照常计时、照常响铃，只是不画；亮屏的那一下按键不做别的事
local OFF_NAMES, OFF_MS = { "30 秒", "1 分钟", "5 分钟", "常亮" }, { 30000, 60000, 300000 } -- 存档里只存第几项
local dark, peek, woke, power = false, false, false, nil -- peek：手动关的屏，看一眼后 10 秒再黑
local function pack_off(o, b) return ((o - 1 ~ 1) >> b & 1) << 7 end -- 两位分开放在两个字节的最高位，旧存档是 0，就是 1 分钟
local function unpack_off(a, b) return ((a >> 7 | b >> 7 << 1) ~ 1) + 1 end
local function sleep_now(by_hand) dark, peek = true, peek or by_hand light(0) end
local function sleepy(o, idle, alarm, rings) -- 到点提醒没响完之前不黑
  local ms = peek and 10000 or OFF_MS[o]
  if alarm and ms and ms < 75000 then ms = 75000 end -- 鸡窝里 math 的函数会被清掉，这里不用
  return not dark and ms and idle >= ms and rings == 0
end
local function gauge(x, y, color) if screen.battery then screen.battery(x, y, color) end end -- 旧固件读不到电量，就不画

local BG, GOLD, SOFT, DIM, HINT, WHITE, OFF = "#0a0d18", "#ffd27a", "#c9d0de", "#59617c", "#8b93a6", "#ffffff", "#2a3046"
local STEP, FULL, DURS, W = 1500, 9000, { 15, 25, 45, 50 }, 128 -- 每步、每颗的秒数；时长；大星球贴图宽
local TABS, TAB_NAMES = { "map", "dex", "badges", "set" }, { "星图", "图鉴", "勋章", "设置" }
local PATH = { [0] = 1, 1, 1, 1, 2, 3, 4, 5, 6, 7 }
local LEVEL = { [0] = 0, 1, 3, 4, 5, 7 } -- 音量 0 到 5 对应语音芯片的档位
local HEAD = PL_HEAD

local S, done, other = {}, "", nil -- 存档；done 每颗 5 字节：种子、番茄数；other 是掌上鸡窝那段
local dn, df = {}, {}  -- 图鉴 20 格：数量、最早第几颗
local state, inside, from, after = "home", false, "map", "home"
local left, dur, since, idle, alarm, resumed, unsaved = 0, 0, 0, 0, false, false, false -- 时间都是毫秒
local queue, sel, dsel, bsel, row, speed = {}, 0, 0, 0, 1, 1 -- row：设置页选中第几项
local fresh = "all" -- 要重画什么："all" 整屏，"sel" 只换选中
local chime, rings, ring_wait, vol_until = nil, 0, 0, nil -- 到点提示：哪种声音、还要响几次、多久后再响
local big, big_seed, hollow, thumbs, thumb_page, shown_min

---------- 规则 ----------
local function part(s, i) for w in s:gmatch("[^|]+") do i = i - 1 if i == 0 then return w end end end -- 长串里用 | 隔开的第 i 段，比表省内存
local function count() return #done // 5 end
local function at(i) return string.unpack("<i4B", done, i * 5 + 1) end
local function add_dex(i)
  local kind, wonder = planet_info((at(i)))
  for _, k in ipairs(wonder > 0 and { kind, 9 + wonder } or { kind }) do dn[k] = dn[k] + 1 if df[k] < 0 then df[k] = i end end
end
local function found(a, b) local n = 0 for k = a, b do if dn[k] > 0 then n = n + 1 end end return n end
local function pick_seed() -- 不和上一颗同类；连着三颗没有新发现，下一颗一定有
  local n, newest, mask = count(), -1, 0
  for k = 0, 19 do newest = math.max(newest, df[k]) if dn[k] > 0 then mask = mask | 1 << k end end
  local last = n > 0 and planet_info((at(n - 1))) or -1
  if mask ~= 0xFFFFF and n - 1 - newest >= 3 then return new_seed(last, mask) end
  return new_seed(last)
end
local function store()
  since = 0
  local run = (state == "focus" or state == "paused") and (left + 999) // 1000 or 0
  unsaved = not save_both(string.pack(HEAD, "PL1", S.dur | S.kvol + 1 << 4 | pack_off(S.off, 0), S.bright | S.vol + 1 << 4 | pack_off(S.off, 1), S.grow, S.here, S.now, S.count, S.secs, S.streak, S.best, S.badges, run, run > 0 and dur // 60000 or 0, count()) .. done, other)
end
-- 芯片只有一个音量，按两者里大的来，小的那个把波形调小
local function chip_volume() sound.volume(LEVEL[math.max(S.vol, S.kvol)]) end
local function sized(c, v) return c[1], math.floor(c[2] * (v / math.max(S.vol, S.kvol)) ^ 1.5), c[3] end
local function go(s) state, idle, fresh, shown_min = s, 0, "all", nil end
local function restore()
  local all, run, mins, n, tag, pos = blocks(load() or ""), 0, 0, 0, nil, nil
  local s = all.PL1
  other = all.CK1
  S = { off = 2, dur = 2, bright = 4, grow = 0, here = 0, count = 0, secs = 0, streak = 0, best = 0, badges = 0 }
  done, resumed = "", false
  for k = 0, 19 do dn[k], df[k] = 0, -1 end
  if s then
    tag, S.dur, S.bright, S.grow, S.here, S.now, S.count, S.secs, S.streak, S.best, S.badges, run, mins, n, pos = string.unpack(HEAD, s)
    done, S.off, S.dur, S.bright = s:sub(pos, pos + n * 5 - 1), unpack_off(S.dur, S.bright), S.dur & 127, S.bright & 127
    for i = 0, count() - 1 do add_dex(i) end
  end
  S.now = S.now or pick_seed()
  S.vol, S.bright = S.bright >> 4, S.bright & 15 -- 亮度的高四位存音量加一，旧存档是 0
  S.vol = S.vol > 0 and math.min(5, S.vol - 1) or 3
  S.kvol, S.dur = S.dur >> 4, S.dur & 15 -- 时长的高四位存按键音量加一，旧存档跟提示音一样
  S.kvol = S.kvol > 0 and math.min(5, S.kvol - 1) or S.vol
  chip_volume()
  go("home")
  if run > 0 then left, dur, resumed = run * 1000, mins * 60000, true go("paused") end
end
local function shown()
  local on = (state == "focus" or state == "paused") and (dur - left) / 1000 or 0
  return math.min(6, (S.grow + on) / STEP)
end
local function ring(c) if S.vol > 0 then sound.play(sized(c, S.vol)) end end
local function remind(c) chime, rings, ring_wait, woke, dark = c, 2, 30000, dark, false ring(c) end -- 响一次，没人按键就每 30 秒再响，共三次
local function start() dur = DURS[S.dur] * 60000 left, resumed = dur, false go("focus") store() end
local EARNED = {
  function() return S.count >= 1 end, function() return count() >= 1 end, function() return S.best >= 4 end,
  function() for i = 0, count() - 1 do local _, _, ring = planet_info((at(i))) if ring then return true end end end,
  function() return found(0, 9) >= 4 end, function() return S.secs >= 36000 end, function() return S.secs >= 180000 end, function() return S.secs >= 360000 end,
  function() return count() >= 10 end, function() return found(10, 19) >= 1 end, function() return found(10, 19) >= 5 end, function() return found(0, 9) == 10 end,
}
local function earn(secs, whole)
  local before, path = S.grow // STEP, PATH[(planet_info(S.now))]
  queue = {}
  S.secs, S.grow = S.secs + secs, S.grow + secs
  if whole then S.count, S.here, S.streak = S.count + 1, math.min(255, S.here + 1), S.streak + 1 S.best = math.max(S.best, S.streak) else S.streak = 0 end
  if S.grow >= FULL then
    if count() < 800 then done = done .. string.pack("<i4B", S.now, S.here) add_dex(count() - 1) end -- 800 颗约 2000 小时，存档就满了
    local i, new = count() - 1, false
    for k = 0, 19 do new = new or df[k] == i end
    queue[1] = { "planet", i, new }
    S.grow, S.here, S.now = S.grow - FULL, 0, pick_seed()
  elseif S.grow // STEP > before then queue[1] = { "stage", part(GOT, path * 5 - 5 + S.grow // STEP), part(STORY, (path * 5 - 6 + S.grow // STEP) * 3 + S.now % 3 + 1) }
  else queue[1] = { "grow", "又长大了一点", string.format("再专注 %d 分钟有新变化", (STEP - S.grow % STEP + 59) // 60) } end
  for i, f in ipairs(EARNED) do if S.badges & 1 << i - 1 == 0 and f() then S.badges = S.badges | 1 << i - 1 queue[#queue + 1] = { "badge", i } end end
end
local function finish() left = 0 earn(dur // 1000, true) after, alarm = "break", true go("news") store() remind(queue[1][1] == "planet" and CHIME_PLANET or CHIME_FOCUS) end
local function give_up()
  local got = (dur - left) // 1000
  after = "home"
  if got >= 300 then earn(got, false) else S.streak = 0 queue = { { "short", "先休息一下也好", "不足 5 分钟，没有计入" } } end
  go("news") store()
  if queue[1][1] == "planet" then ring(CHIME_PLANET) end
end
local function rest() dur = (S.streak % 4 == 0 and 15 or 5) * 60000 left = dur go("break") end
local function tick(dt)
  idle = idle + dt
  if alarm and rings > 0 then ring_wait = ring_wait - dt if ring_wait <= 0 then rings, ring_wait = rings - 1, 30000 ring(chime) end end
  dt = dt * speed
  if state == "focus" then
    left, since = left - dt, since + dt
    if left <= 0 then finish() elseif since >= 300000 then store() end
  elseif state == "break" then
    left = left - dt
    if left <= 0 then left, alarm = 0, true go("rested") remind(CHIME_REST) end
  end
end
local function running() return state == "focus" or state == "paused" or state == "break" end
local function listing() return state == "detail" or inside and (state == "map" or state == "dex" or state == "badges") end
local function move(d, page)
  local n, size = count(), 6
  if state == "dex" then n, size = 20, 10 elseif state == "badges" then n, size = #BADGES, 4 end
  local v = state == "dex" and dsel or state == "badges" and bsel or sel
  local old = v
  if page then v = math.max(0, math.min(n - 1, v + d * size)) else v = (v + d) % n end
  if state == "dex" then dsel = v elseif state == "badges" then bsel = v else sel = v end
  local same = state == "badges" or state == "dex" and old // 10 == v // 10 or state == "map" and old // 6 == v // 6
  if fresh ~= "all" then fresh = same and "sel" or "all" end
end
local SETTING = { "vol", "kvol", "bright", "off" }
local function act(k) -- "-" "+" "m" "hold"。机身上加号在左、减号在右：调数值看加减，移动光标看左右
  local d = k == "+" and 1 or k == "-" and -1 or nil
  if alarm then sound.stop() end
  idle, alarm, rings, peek = 0, false, 0, peek and running()
  if state == "home" then
    if d then S.dur = math.max(1, math.min(#DURS, S.dur + d)) fresh = "all"
    elseif k == "m" then start()
    else sel, inside = math.max(0, count() - 1), false go("map") end
  elseif state == "focus" or state == "paused" or state == "break" then
    if d then S.bright = math.max(0, math.min(4, S.bright + d))
    elseif state == "break" then if k == "m" then start() else go("home") end
    elseif k == "hold" then give_up()
    else go(state == "focus" and "paused" or "focus") store() end
  elseif state == "news" then
    if d then return end
    if k == "m" then table.remove(queue, 1) fresh = "all" else queue, after = {}, "home" end
    if #queue == 0 then if after == "break" then rest() else go("home") end end
  elseif state == "rested" then if not d then if k == "m" then start() else go("home") end end
  elseif state == "detail" then if d then move(-d) else go(from) end
  elseif not inside then
    if d then for i, t in ipairs(TABS) do if t == state then go(TABS[(i - 1 - d) % #TABS + 1]) break end end
    elseif k == "hold" then go("home")
    elseif state ~= "map" or count() > 0 then inside, fresh = true, "all" end
  elseif state == "set" then
    if k == "m" then row, fresh = row % 4 + 1, "sel"
    elseif k == "hold" then inside, fresh = false, "all"
    else
      local n = SETTING[row]
      S[n], fresh = math.max(row // 4, math.min(row > 2 and 4 or 5, S[n] + d)), "sel"
      chip_volume() store()
    end
  elseif d then move(-d)
  elseif k == "hold" or state == "badges" then inside, fresh = false, "all"
  elseif state == "map" then from = "map" go("detail")
  elseif dn[dsel] > 0 then sel, from = df[dsel], "dex" go("detail") end
end

local function look_now() return table.concat({ state, tostring(inside), sel, dsel, bsel, row, #queue, S.dur, S.bright, S.vol, S.kvol, S.off }, " ") end
local function tap(c) if S.kvol > 0 then sound.key(sized(c, S.kvol)) end end
local function press(k) -- 做完再决定配哪种声音
  local st, was_in, was = state, inside, look_now()
  act(k)
  local changed = look_now() ~= was
  if st == "set" and was_in and row == 1 and changed and k ~= "m" and k ~= "hold" then ring({ 900, CHIME_REST[2], { 0, 1319, 90 } }) -- 调提示音就响一声提示音
  elseif k == "+" or k == "-" then if st ~= "news" and st ~= "rested" then tap(changed and KEY_MOVE or KEY_EDGE) end
  elseif state == "focus" and st ~= "paused" then tap(KEY_START)
  elseif not changed then tap(KEY_EDGE)
  elseif k == "hold" and st ~= "home" or st == "focus" or st == "detail" or st == "badges" and was_in then tap(KEY_BACK)
  else tap(KEY_ENTER) end
end

---------- 画面 ----------
local text, rect = screen.text, screen.rect
local function even(v) return math.floor(v / 2 + .5) * 2 end
local STAR = { "#cfd8ee", DIM, "#2b3147" }
local function sky(y0, y1)
  rect(0, y0, 240, y1 - y0, BG)
  for i = 1, #STARS, 3 do local x, y, c = STARS:byte(i, i + 2) if y >= y0 and y < y1 - 1 then rect(x, y, 2, 2, STAR[c]) end end
end
local function clock() return (millis() % 36000000) / 1000 end
local function free() big, big_seed, thumbs, thumb_page = nil, nil, nil, nil collectgarbage() end
local function need(seed)
  if big_seed ~= seed then
    free()
    big, big_seed = planet(seed, W), seed
    local kind, wonder = planet_info(seed)
    hollow = kind == 8 or wonder == 10 -- 碎裂和方块的轮廓会变，先擦掉再画
  end
  return big
end
local turn = 0
local function ball(x, y, r, dark)
  local p = need(S.now)
  if state ~= "paused" then turn = clock() / (dark and 60 or 40) end
  if hollow then screen.circle(x, y, r * 2, BG) end
  screen.planet(p, x, y, r, turn, shown(), 2, dark)
end
local function ticks(x, y, r, n, on, color)
  for i = 0, n - 1 do
    local a = i / n * 6.2832 - 1.5708
    rect(even(x + math.cos(a) * r) - 2, even(y + math.sin(a) * r) - 2, 4, 4, i < on and color or OFF)
  end
end
local function corners(x, y, w, h, color)
  for u = -1, 1, 2 do for v = -1, 1, 2 do
    rect(x + u * w - (u > 0 and 8 or 0), y + v * h - (v > 0 and 2 or 0), 8, 2, color)
    rect(x + u * w - (u > 0 and 2 or 0), y + v * h - (v > 0 and 8 or 0), 2, 8, color)
  end end
end
local function tabs(right)
  for i, t in ipairs(TABS) do
    local on, x = t == state, i * 44 - 36
    text(TAB_NAMES[i], x, 18, 18, on and (inside and WHITE or GOLD) or DIM, "left")
    if on then rect(x, 31, 36, 2, inside and DIM or GOLD) end
  end
  text(inside and right or state == "map" and count() == 0 and "" or "按 M", 232, 18, 18, HINT, "right")
end
local function hours(s) return s < 3600 and s // 60 .. " 分钟" or string.format("%d.%d 小时", s // 3600, s % 3600 // 360) end
local function look(seed) local k, w = planet_info(seed) return NAMES[k + 1] .. (w > 0 and " · " .. NAMES[10 + w] or "") end
local function named(seed) local _, _, _, name = planet_info(seed) return name end
local function icon(seed, x, y, r, turn_or_world, grow, k) -- 画一次就释放
  local p = planet(seed, 40)
  if grow then screen.planet(p, x, y, r, turn_or_world, grow, k or 1) else screen.world(p, x, y, r, turn_or_world, k or 1) end
  p = nil
  collectgarbage()
end
local TOMATO = { "...gg.g..", "..ggggg..", ".rrgggrr.", "rwwrrrrrr", "rwrrrrrrr", "rrrrrrrrd", "rrrrrrrrd", ".rrrrrdd.", "..rdddd.." }
local TC = { g = "#6fbf5a", r = "#e4572e", w = "#ffb59a", d = "#a83a22" }
local function tomato(x, y, k)
  for j, row in ipairs(TOMATO) do
    local i = 1
    while i <= 9 do
      local c, n = row:sub(i, i), i
      while n < 9 and row:sub(n + 1, n + 1) == c do n = n + 1 end
      if TC[c] then rect(x + (i - 1) * k - 9 * k // 2, y + (j - 1) * k - 9 * k // 2, (n - i + 1) * k, k, TC[c]) end
      i = n + 1
    end
  end
end
local function half(r, v) local q = r * r - (v + .5) * (v + .5) return q > 0 and math.floor(math.sqrt(q) + .5) or 0 end
local function rim(x, y, k, color) -- 勋章的圆边
  for v = -11, 10 do local a, b = half(11, v), half(9.4, v) rect(x - a * 2 * k, y + v * 2 * k, (a - b) * 2 * k, 2 * k, color) rect(x + b * 2 * k, y + v * 2 * k, (a - b) * 2 * k, 2 * k, color) end
end
local function badge(i, x, y, got, k)
  for v = -10, 9 do local b = half(9.4, v) rect(x - b * 2 * k, y + v * 2 * k, b * 4 * k, 2 * k, got and "#1c2742" or "#121626") end
  rim(x, y, k, got and GOLD or OFF)
  if not got then text("?", x, y + 1, 20 * k, "#3d4560")
  elseif i == 1 then tomato(x, y, 3 * k)
  elseif i == 2 then icon(KIND_ICON[1], x, y, 7 * k, .3, 4, 2)
  elseif i == 3 then for j = 0, 3 do tomato(x + (j % 2 * 14 - 7) * k, y + (j // 2 * 14 - 7) * k, k) end
  elseif i == 4 then icon(RING_ICON, x, y, 10 * k, 3)
  elseif i == 5 then for j = 0, 3 do icon(KIND_ICON[({ 1, 4, 5, 6 })[j + 1]], x + (j % 2 * 14 - 7) * k, y + (j // 2 * 14 - 7) * k, 7 * k, .2, 5) end
  elseif i <= 8 then text(({ "10", "50", "100" })[i - 5], x, y + 1, (i == 8 and 17 or 21) * k, GOLD)
  elseif i == 9 then for j, o in ipairs({ { 0, -1, 5 }, { -11, 6, 3 }, { 11, -8, 3 }, { 9, 9, 3 }, { -9, -10, 3 } }) do icon(KIND_ICON[j], x + o[1] * k, y + o[2] * k, o[3] * k, .2, 5) end
  elseif i == 10 then icon(WONDER_ICON[1], x, y, 11 * k, 3)
  elseif i == 11 then for j = 0, 3 do icon(WONDER_ICON[j + 2], x + (j % 2 * 14 - 7) * k, y + (j // 2 * 14 - 7) * k, 7 * k, .1, 6) end
  else for j = 0, 9 do local a = j * .6283 icon(KIND_ICON[j + 1], math.floor(x + math.sin(a) * 13 * k + .5), math.floor(y - math.cos(a) * 13 * k + .5), 4 * k, .2, 5) end end
end
local function region(y0, y1, f) screen.clip(0, y0, 240, y1 - y0) sky(y0, y1) f() screen.clip() end
local function lines(y, a, size, color, b, y2) rect(0, y, 240, 240 - y, BG) if a then text(a, 120, y + 18, size, color) end if b then text(b, 120, y2, 18, SOFT) end end

local paint, animate = {}, {}
function paint.home()
  gauge(236, 13, HINT) ticks(120, 84, 79, 6, S.grow // STEP, GOLD)
  text(tostring(DURS[S.dur]), 104, 189, 44, WHITE) text("分钟", 156, 195, 20, SOFT)
  if vol_until then
    text(S.vol > 0 and "提示音" or "提示音关", S.vol > 0 and 76 or 120, 226, 18, GOLD)
    if S.vol > 0 then for i = 1, 5 do rect(106 + i * 12, 232 - i * 3, 8, i * 3, i <= S.vol and GOLD or OFF) end end
  else text(unsaved and "存档没有写进去" or "长按 M 看星图", 120, 226, 18, unsaved and "#ff8a7a" or HINT) end
  if S.dur < #DURS then rect(24, 189, 16, 2, HINT) rect(31, 182, 2, 16, HINT) end
  if S.dur > 1 then rect(200, 189, 16, 2, HINT) end
end
function animate.home() ball(120, 84, 36) end
local function minutes()
  local m = (left + 59999) // 60000
  if m == shown_min then return end
  shown_min = m
  if state == "break" then lines(200) text("休息 " .. m .. " 分", 120, 214, 22, "#8fa3cf") return end
  local off = state == "paused"
  ticks(120, 104, 99, dur // 60000, (dur - left) // 60000, off and DIM or "#7fe0c8")
  rect(0, 210, 240, 30, BG)
  text((off and (resumed and "接着上次，还有 " or "暂停，还有 ") or "还有 ") .. m .. " 分", 120, 222, 20, off and GOLD or SOFT)
end
function animate.focus() minutes() ball(120, 104, 43) end
animate.paused = animate.focus
function paint.focus() gauge(236, 13, DIM) end
paint.paused = paint.focus
animate["break"] = function()
  minutes()
  region(0, 198, function()
    local a = (dur - left) / dur * 6.2832
    local x, y, front = even(120 + math.cos(a) * 96), even(100 + math.sin(a) * 26.9 - math.cos(a) * 26.9), math.sin(a) > 0
    if not front then screen.rock(x, y, 7) end
    ball(120, 100, 32, true)
    if front then screen.rock(x, y, 7) end
    gauge(236, 13, DIM)
  end)
end
function paint.news()
  local n = queue[1]
  if n[1] == "planet" then local s = at(n[2]) text(named(s) .. "，养成了", 120, 184, 26, GOLD) text(string.format("第 %d 颗 · %s", n[2] + 1, look(s)), 120, 215, 18, SOFT)
  elseif n[1] == "badge" then free() badge(n[2], 120, 88, true, 3) text(BADGES[n[2]][1], 120, 188, 26, GOLD) text(BADGES[n[2]][2], 120, 217, 18, SOFT)
  else text(n[2], 120, 182, 26, n[1] == "short" and SOFT or GOLD) text(n[3], 120, 214, 18, SOFT) end
end
function animate.news()
  local n = queue[1]
  if n[1] == "planet" then region(0, 168, function() screen.world(need((at(n[2]))), 120, 92, 32, clock()) if n[3] then text("图鉴新发现", 120, 14, 18, "#7fe0c8") end end)
  elseif n[1] ~= "badge" then ball(120, 80, 36) end
end
function paint.rested() text("休息好了", 120, 186, 26, GOLD) text("按 M 开始下一个", 120, 216, 18, SOFT) end
function animate.rested() ball(120, 88, 36) end
function paint.map()
  local n = count()
  if fresh == "all" then tabs(string.format("%d/%d", sel // 6 + 1, (n + 5) // 6)) end
  if inside then local s = at(sel) lines(192) text(string.format("第 %d 颗 %s", sel + 1, named(s)), 120, 203, 20, GOLD) text(look(s), 120, 227, 18, SOFT)
  else
    text(n > 0 and string.format("%d 颗星球 · %d 个番茄", n, S.count) or S.secs > 0 and "第一颗还在长" or "第一颗星球在等你", 120, 203, 18, SOFT)
    if S.secs > 0 then text("累计专注 " .. hours(S.secs), 120, 227, 18, SOFT) end
  end
end
function animate.map()
  local page, n = sel // 6, count()
  if thumb_page ~= page then
    free()
    thumbs, thumb_page = {}, page
    for i = 0, 5 do if page * 6 + i < n then thumbs[i] = planet((at(page * 6 + i)), 48) end end
  end
  region(36, 191, function()
    local t = clock()
    for i = 0, 5 do
      local x, y = 44 + i % 3 * 76, 78 + i // 3 * 72
      if thumbs[i] then screen.world(thumbs[i], x, y, 10, t + i * 7) else ticks(x, y, 18, 12, 0) end
      if inside and page * 6 + i == sel then corners(x, y, 34, 32, GOLD) end
    end
  end)
end
function paint.detail() local s, n = at(sel) lines(168) text(string.format("第 %d 颗 %s", sel + 1, named(s)), 120, 182, 26, GOLD) text(look(s) .. " · " .. (n > 0 and n .. " 个番茄" or "一点点养成"), 120, 214, 18, SOFT) end
function animate.detail() region(0, 168, function() screen.world(need((at(sel))), 120, 92, 32, clock()) end) end
local marked
function paint.dex()
  local pg = dsel // 10
  local function spot(j) return 28 + j % 5 * 46, 72 + j % 10 // 5 * 58 end
  if fresh == "all" then
    free() tabs(pg + 1 .. "/2") marked = nil
    for j = pg * 10, pg * 10 + 9 do
      local x, y = spot(j)
      if dn[j] > 0 then screen.clip(x - 22, y - 26, 44, 52) icon(at(df[j]), x, y, 13, j * 5) screen.clip() else ticks(x, y, 14, 10, 0) text("?", x, y + 1, 20, "#3d4560") end
    end
  end
  if not inside then text(string.format("种类 %d/10 · 奇观 %d/10", found(0, 9), found(10, 19)), 120, 200, 20, SOFT) return end
  if marked then local x, y = spot(marked) corners(x, y, 22, 26, BG) end
  marked = dsel
  local x, y = spot(dsel) corners(x, y, 22, 26, GOLD)
  local has = dn[dsel] > 0
  lines(166) text(has and NAMES[dsel + 1] or pg == 1 and "还没遇到的奇观" or "还没遇到的种类", 120, 184, 24, has and GOLD or SOFT)
  text(has and string.format("养成 %d 颗，最早是第 %d 颗", dn[dsel], df[dsel] + 1) or CLUE[dsel + 1], 120, 213, 18, SOFT)
end
function paint.badges()
  local function spot(i) return 36 + i % 4 * 56, 64 + i // 4 * 46 end
  local function has(i) return S.badges & 1 << i ~= 0 end
  local n = 0 for i = 0, #BADGES - 1 do if has(i) then n = n + 1 end end
  if fresh == "all" then
    free() tabs(n .. "/" .. #BADGES) marked = nil
    for i = 0, #BADGES - 1 do local x, y = spot(i) badge(i + 1, x, y, has(i), 1) end
  end
  if not inside then text("已得到 " .. n .. " 枚勋章", 120, 210, 20, SOFT) return end
  if marked then local x, y = spot(marked) rim(x, y, 1, has(marked) and GOLD or OFF) end
  marked = bsel
  local x, y = spot(bsel) rim(x, y, 1, WHITE)
  lines(182) text(BADGES[bsel + 1][1], 120, 201, 22, has(bsel) and GOLD or SOFT) text(BADGES[bsel + 1][2], 120, 226, 18, SOFT)
end

local function bars(x, y, n, color) for i = 1, 5 do rect(x + i * 16, y + 8 - i * 4, 11, i * 4, i <= n and color or OFF) end end
function paint.set()
  if fresh == "all" then free() tabs("") end
  rect(0, 40, 240, 200, BG)
  for i, o in ipairs({ { "提示音", S.vol }, { "按键音", S.kvol }, { "亮度", S.bright + 1 }, { "自动黑屏" } }) do
    local y, on = 20 + i * 42, inside and i == row
    text(o[1], 26, y, 22, on and GOLD or SOFT, "left")
    if i == 4 then text(OFF_NAMES[S.off], 164, y, 20, on and GOLD or HINT)
    elseif o[2] == 0 then text("静音", 164, y, 20, on and GOLD or DIM) else bars(110, y + 2, o[2], on and GOLD or HINT) end
    if on then rect(12, y - 12, 4, 24, GOLD) end
  end
  text(not inside and "声音、亮度和省电" or row == 4 and "专注时按住左右键，马上黑" or "加减调大小，按 M 换一项", 120, 222, 18, HINT)
end

local function frame()
  if dark then return end
  if running() or state == "home" then local p = battery and battery() if p ~= power then power, fresh, shown_min = p, "all", nil end end
  if fresh then
    if fresh == "all" then sky(0, 240) end
    if paint[state] then paint[state]() end
    fresh = nil
  end
  if animate[state] then animate[state]() end
  local full = 20 + S.bright * 20
  if (state == "focus" or state == "break") and idle > 10000 then full = full * (state == "focus" and 4 or 5) // 10
  elseif alarm then full = math.floor(65 + 35 * math.sin(clock() * 3)) end
  if woke then screen.show() woke = false end -- 先换好画面再亮
  light(full)
end
local function wake() dark, woke, idle, fresh, shown_min = false, true, 0, "all", nil frame() end

---------- 按键 ----------
local down, first, dur_before, bright_before = {}, {}, 1, 4
for _, k in ipairs({ "-", "+" }) do on_key(k, function() if dark then return wake() end down[k], first[k], dur_before, bright_before = millis(), true, S.dur, S.bright press(k) frame() end) end
local function volume(d) -- 首页按住音量键：调声音，按下时改掉的时长退回去
  S.dur, S.vol, vol_until, fresh = dur_before, math.max(0, math.min(5, S.vol + d)), millis() + 2000, "all"
  chip_volume() ring({ 900, CHIME_REST[2], { 0, 1319, 90 } }) store() frame()
end
on_key("m", function() if dark then return wake() end down.m = millis() sound.open() end) -- 声音要等松手才知道，先把通道打开
every(40, function()
  local t = millis()
  if down.m then
    if t - down.m >= 1000 then down.m = nil press("hold") frame() elseif not key("m") then down.m = nil press("m") frame() end
  end
  for _, k in ipairs({ "-", "+" }) do
    if down[k] and not key(k) then down[k] = nil
    elseif down[k] and t - down[k] >= 500 then -- 按住翻页；先退回按下时走的那一格
      down[k] = t - 50
      if state == "home" then volume(k == "+" and 1 or -1) elseif state == "set" and inside then press(k) frame() end
      if running() then S.bright, down[k] = bright_before, nil sleep_now(true) end -- 专注、暂停、休息时按住左右键：黑屏
      if listing() then local d, was = k == "+" and -1 or 1 if first[k] then move(-d) end was = look_now() move(d, true) tap(look_now() ~= was and KEY_PAGE or KEY_EDGE) first[k], idle = false, 0 frame() end
    end
  end
end)
local last = millis()
every(200, function()
  local t = millis() tick(t - last) last = t
  if vol_until and t - vol_until >= 0 then vol_until = nil if state == "home" then fresh = "all" end end
  if state == "home" then peek = false end
  if sleepy(S.off, idle, alarm, rings) then sleep_now() end
  frame()
  if mem() > 74000 then collectgarbage() end -- 给系统多留一点
end)
-- 电脑上测试用：./xh.py msg speed 60、msg key hold、msg dump、msg wipe yes
on_message(function(a, b)
  if a == "speed" then speed = math.max(1, math.min(600, tonumber(b) or 1))
  elseif a == "key" then if dark then wake() else press(b) frame() end
  elseif a == "dark" then sleep_now(true)
  elseif a == "nap" then idle_sleep(b == "on")
  elseif a == "ring" then ring(b == "planet" and CHIME_PLANET or b == "rest" and CHIME_REST or CHIME_FOCUS)
  elseif a == "vol" then S.vol = math.max(0, math.min(5, tonumber(b) or 3)) chip_volume() store()
  elseif a == "sound" then print("SOUND\n" .. sound.log()) print("STATS", sound.stats())
  elseif a == "tune" then local x, y, z = b:match("(%d+),(%d+),(%d+)") sound.tune(tonumber(x), tonumber(y), tonumber(z))
  elseif a == "cmd" then local c, v = b:match("^(%x+):?(%x*)$") sound.cmd(tonumber(c, 16), (v:gsub("%x%x", function(h) return string.char(tonumber(h, 16)) end)))
  elseif a == "wipe" and b == "yes" then save(other or "PL0") restore() store() -- 只清星球
  elseif a == "dump" then local f, m = sysmem() print("STATE", state, inside, "left", left, "grow", S.grow, "count", S.count, "secs", S.secs, "done", count(), "dex", found(0, 19), "badges", S.badges, "sel", sel, "vol", S.vol, "kvol", S.kvol, "bright", S.bright, "dur", S.dur, "off", S.off, "dark", dark and 1 or 0, "batt", battery and battery() or -1, "mv", battery and select(2, battery()) or -1, "rings", rings, "free", f, m, "lua", (mem())) end
end)
sound.tune(640, 40, 6000) -- 真机量过：每块 40 毫秒、提前 40 毫秒最稳，再小语音芯片会停住
restore()
frame()
