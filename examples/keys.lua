-- 按键互动：音量键调亮度，M 键翻页
local level, page = 60, 1

local function draw()
  screen.clear("#2c2040")
  if page == 1 then
    screen.text("亮度 " .. level, 120, 80, 40)
    screen.bar(30, 124, 180, 18, level, "#f7e2a6", "#5b4579")
    screen.text("M 键翻页", 120, 194, 18, "#cbb8e3")
  else
    screen.text("第二页", 120, 90, 40)
    local used, max = mem()
    screen.text("内存 " .. used // 1024 .. " / " .. max // 1024 .. " KB", 120, 146, 22, "#f7e2a6")
    screen.text("M 键返回", 120, 194, 18, "#cbb8e3")
  end
end

local function change(step)
  level = math.max(10, math.min(100, level + step))
  light(level)
  draw()
end

on_key("+", function() change(10) end)
on_key("-", function() change(-10) end)
on_key("m", function() page = 3 - page; draw() end)
draw()
