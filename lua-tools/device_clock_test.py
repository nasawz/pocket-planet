"""真机时钟和声音检查，不动进度，约 80 秒：时钟有没有跳；空闲省电开、关时提示音断没断（会响八次铃）。先装好番茄钟"""
import os, re, sys, time
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import xh
L = []; d = xh.Device(sys.argv[1] if len(sys.argv) > 1 else xh.find_port(), L.append)
d.upload(b'''local last, reads, up, back, late = millis(), 0, 0, 0, 0
every(20, function() local t = millis() if t - last > 100 then late = late + 1 print("JUMP", last, t) end last = t
  for _ = 1, 400 do t = millis() if t < last then back = back + 1 print("BACK", last, t) elseif t - last > 15 then up = up + 1 print("UP", last, t) end last = t reads = reads + 1 end end)
every(5000, function() print("CLOCK", millis(), reads, up, back, late) last = millis() end)''')
t = time.time()
while time.time() - t < 33:
    for l in d.lines(1): (("JUMP" in l or "BACK" in l or "UP" in l or "ERR" in l) and print(l)); m = l if "CLOCK" in l else None; m and print(l, flush=True)
d.ask("#BOOT", "#OK boot"); list(d.lines(1))
def stats(): d.ask("#MSG sound", "#OK msg"); r = "\n".join(d.lines(.6)); return [int(x) for x in re.search(r"STATS\t(.*)", r)[1].split("\t")]
for on in ("on", "off") * 2:
    d.ask("#MSG nap\t" + on, "#OK msg"); a = stats()
    for _ in range(2): d.ask("#MSG ring\tfocus", "#OK msg"); list(d.lines(4))
    b = stats(); print("空闲省电", on, "断续次数", b[3] - a[3], "送出", b[2] - a[2], "块", flush=True)
d.ask("#MSG nap\ton", "#OK msg")
