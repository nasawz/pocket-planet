"""真机检查电量、黑屏和空闲省电，不改进度，约 40 秒。先装好任意一个番茄钟并停在首页。用法：device_power_test.py [串口]"""
import os, re, sys, time
sys.dont_write_bytecode = True; W = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, W); import xh
L, fails = [], 0; d = xh.Device(sys.argv[1] if len(sys.argv) > 1 else xh.find_port(), L.append)
def check(n, ok, i=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", n, "" if ok else repr(i)[-400:], flush=True)
def msg(*a): d.ask("#MSG " + "\t".join(a), "#OK msg")
def dump():
    L.extend(d.lines(.05)); L.clear(); msg("dump"); end = time.time() + 2; m = None
    while not m and time.time() < end: L.extend(d.lines(.08)); m = re.search(r"#LOG STATE\t(.*)", "\n".join(L))
    if not m: raise SystemExit("没有回应：%r" % L[-5:])
    v = m[1].split("\t"); o = dict(state=v[0]); i = 2
    while i < len(v): o[v[i]] = int(v[i + 1]); i += 3 if v[i] == "free" else 2
    return o
s = dump()
if s["state"] != "home": raise SystemExit("请先回到首页：%r" % s)
print("    电量 %d%%，按三分之一分压推算 %d 毫伏，剩余内存 %d" % (s["batt"], s["mv"], s["free"])); check("读得到电量", 3000 < s["mv"] < 4500, s)
for i in range(3):
    msg("dark"); time.sleep(.3 if i == 1 else 1.5); a = dump(); msg("key", "m"); time.sleep(.6); b = dump(); check("第 %d 次黑屏再亮，没有误开始" % (i + 1), a["dark"] == 1 and b["dark"] == 0 and b["state"] == "home", (a, b))
v = []
for on in ("off", "on") * 2: msg("nap", on); time.sleep(6); v.append(dump()["mv"])
print("    空闲省电 关、开、关、开时的电压：", v); msg("nap", "on"); e = dump(); check("内存没有越用越少", s["free"] - e["free"] < 3000, (s["free"], e["free"])); print("失败", fails); sys.exit(fails > 0)
