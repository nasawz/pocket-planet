-- 计时器：M 键归零，音量键换底色
local colors = { "#0c1426", "#4a1f14", "#15382f", "#2c2040" }
local n, t0 = 1, millis()

local function draw()
  local s = (millis() - t0) // 1000
  screen.clear(colors[n])
  screen.text("已经过去", 120, 66, 22, "#c9d0de")
  screen.text(string.format("%02d:%02d", s // 60, s % 60), 120, 126, 72)
  screen.text("M 键归零", 120, 196, 18, "#c9d0de")
end

on_key("m", function() t0 = millis(); draw() end)
on_key("+", function() n = n % #colors + 1; draw() end)
on_key("-", function() n = (n - 2) % #colors + 1; draw() end)
every(1000, draw)
draw()
