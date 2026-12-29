-- 没有收到脚本时运行的默认画面，也可用来检查按键
local names = { ["+"] = "音量 +", ["-"] = "音量 -", m = "M 键" }
local hint = "按键试试看"

local function draw()
  screen.clear("#0c1426")
  screen.text("你好，小鸿", 120, 62, 40)
  screen.text("等待 Lua 脚本", 120, 114, 24, "#5ac8fa")
  screen.text(hint, 120, 156, 22, "#ffc850")
  local s = millis() // 1000
  screen.text(string.format("已运行 %02d:%02d:%02d", s // 3600, s // 60 % 60, s % 60), 120, 200, 18, "#aab4c8")
end

for k, name in pairs(names) do
  on_key(k, function() hint = "按下了 " .. name; print("key", k); draw() end)
end
every(1000, draw)
draw()
