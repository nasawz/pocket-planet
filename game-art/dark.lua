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
