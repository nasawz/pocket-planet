-- 贪吃蛇：音量 - 左转，音量 + 右转，M 键重新开始。可以穿墙
local N, C = 15, 16                      -- 15x15 格，每格 16 像素
local dirs = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } }
local snake, dir, turn, food, dead, score

local function cell(p, color) screen.rect(p % N * C + 1, p // N * C + 1, C - 2, C - 2, color) end
local function on_snake(p)
  for _, q in ipairs(snake) do if q == p then return true end end
end
local function new_food()
  repeat food = math.random(0, N * N - 1) until not on_snake(food)
  cell(food, "#ff6b5e")
end
local function restart()
  snake, dir, turn, dead, score = { 112, 111, 110 }, 2, 0, false, 0
  screen.clear("#10261c")
  for _, p in ipairs(snake) do cell(p, "#8be28b") end
  new_food()
end

every(220, function()
  if dead then return end
  dir = (dir - 1 + turn) % 4 + 1
  turn = 0
  local h = snake[1]
  local x, y = (h % N + dirs[dir][1]) % N, (h // N + dirs[dir][2]) % N
  local p = y * N + x
  if on_snake(p) then
    dead = true
    screen.rect(20, 76, 200, 88, "#000000")
    screen.text("得分 " .. score, 120, 104, 30)
    screen.text("M 键再来一次", 120, 142, 20, "#ffc850")
    return
  end
  table.insert(snake, 1, p)
  cell(p, "#c8ffb0")
  cell(snake[2], "#8be28b")
  if p == food then
    score = score + 1
    new_food()
  else
    cell(table.remove(snake), "#10261c")
  end
end)
on_key("-", function() turn = -1 end)
on_key("+", function() turn = 1 end)
on_key("m", restart)
restart()
