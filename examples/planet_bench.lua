-- 测星球的生成、绘制、刷屏速度和内存。./xh.py run examples/planet_bench.lua，结果会打印在电脑上，也显示在屏幕上
local names = { "海陆", "深海", "荒漠", "冰原", "气态", "晶体", "熔火", "机械", "碎裂", "菌林", "方块" }
local seeds = { 2028, 2032, 2067, 2042, 2026, 2034, 2036, 2035, 2068, 2027, 2089 }
local N = 8
local function memory(tag)
  collectgarbage() local f, m = sysmem()
  print(string.format("MEM %-10s free=%d largest=%d lua=%d", tag, f, m, (mem())))
end
local function timed(n, f) local t = millis() for i = 1, n do f(i) end return (millis() - t) / n end

memory("start")
local worst_new, worst_frame = 0, 0
for i, seed in ipairs(seeds) do
  screen.clear("#0a0d18") screen.text(names[i], 120, 222, 20, "#c9d0de") sleep(10)
  local p
  local t_new = timed(1, function() p = planet(seed) end) sleep(10)
  local t_map = timed(1, function() screen.planet(p, 120, 104, 43, 0, 4.7) end) sleep(10)
  local t_draw = timed(N, function(k) screen.planet(p, 120, 104, 43, k / 20, 4.7) end) sleep(10)
  local t_full = timed(N, function(k) screen.planet(p, 120, 104, 43, k / 20, 6) end) sleep(10)
  local t_both = timed(N, function(k) screen.planet(p, 120, 104, 43, k / 20, 6) screen.show() end) sleep(10)
  print(string.format("BIG %d new=%.0f first=%.0f draw=%.1f full=%.1f show=%.1f", i - 1, t_new, t_map, t_draw, t_full, t_both - t_full))
  worst_new = math.max(worst_new, t_new) worst_frame = math.max(worst_frame, t_both)
  if i == 1 then memory("one big") end
  p = nil collectgarbage() sleep(300)
end
-- 星图一页：六颗小贴图
screen.clear("#0a0d18") sleep(10)
local small, t = {}, millis()
for i = 1, 6 do small[i] = planet(seeds[i + 4], 48) end
print(string.format("SMALL new=%.1f each", (millis() - t) / 6)) sleep(10)
local function page(k) for i = 1, 6 do screen.planet(small[i], 44 + (i - 1) % 3 * 76, 78 + (i - 1) // 3 * 72, 10, k / 20, 6) end end
page(0) sleep(10)
print(string.format("SMALL page draw=%.1f", timed(N, page))) sleep(10)
memory("six small") sleep(1500)
small = nil memory("small freed")
-- 大星球用几种贴图宽度，看内存和速度
for _, w in ipairs({ 176, 160, 144, 128, 112 }) do
  local p
  local t_new = timed(1, function() p = planet(seeds[9], w) end) screen.planet(p, 120, 104, 43, 0.1, 6) sleep(10)
  print(string.format("WIDTH %d new=%.0f draw=%.1f", w, t_new, timed(N, function(k) screen.planet(p, 120, 104, 43, k / 20, 6) end))) sleep(10)
  memory("width " .. w) p = nil collectgarbage() sleep(200)
end
local big = planet(seeds[1])
-- 连续转 6 秒，数帧数
screen.clear("#0a0d18") screen.text("还有 10 分", 120, 222, 20, "#c9d0de") sleep(10)
local start, frames = millis(), 0
while millis() - start < 6000 do screen.planet(big, 120, 104, 43, (millis() - start) / 40000, 4.6) sleep(1) frames = frames + 1 end
local fps = frames * 1000 / (millis() - start)
print(string.format("SPIN fps=%.1f", fps)) memory("end")
screen.clear("#0a0d18")
screen.text("测速完成", 120, 40, 26, "#ffd27a")
screen.text(string.format("生成最慢 %d 毫秒", worst_new // 1), 120, 90, 20)
screen.text(string.format("一帧最慢 %d 毫秒", worst_frame // 1), 120, 125, 20)
screen.text(string.format("每秒 %.1f 帧", fps), 120, 160, 20)
screen.text(string.format("剩余内存 %d KB", sysmem() // 1024), 120, 195, 20)
print("BENCH DONE")
