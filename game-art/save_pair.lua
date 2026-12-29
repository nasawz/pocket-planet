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
