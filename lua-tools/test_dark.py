"""黑屏和电量测试：test_dark.py 输出文件夹。四段同时跑，约一分钟。"""
import os, re, subprocess, sys, time
T = os.path.dirname(os.path.abspath(__file__)); W = os.path.dirname(T); sys.path.insert(0, W); sys.dont_write_bytecode = True; import xh
OUT = sys.argv[1]; WHO, PART = (sys.argv[2:] + ["", ""])[:2]; xh.STATE_DIR = os.environ.get("XH_STATE", "/tmp/xh-dark-%d" % os.getpid()); FLASH = OUT + "/dark_%d.bin" % os.getpid(); log, errs, fails, top = [], [], 0, 0
def check(n, ok, i=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", WHO, n, "" if ok else repr(i)[-400:], flush=True)
def start(): global p, d; p = subprocess.Popen([os.environ.get("XH_SIM", T + "/sim"), FLASH], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); d = xh.Device(p.stdout.readline().strip(), log.append); drain(.5)
def drain(t): log.extend(d.lines(t)); r = "\n".join(log); log.clear(); errs.extend(re.findall("#ERR.*", r)); return r
def sim(c): p.stdin.write(c + "\n"); p.stdin.flush(); return p.stdout.readline()
def stat(): return {k: int(v) for k, v in re.findall(r"(\w+)=(-?\d+)", sim("stat"))}
def down(k, v): sim("key %d %d" % ("-m+".index(k), v))
def key(k, hold=.07): down(k, 1); time.sleep(hold); down(k, 0); time.sleep(.12)
def msg(*a): d.ask("#MSG " + "\t".join(a), "#OK msg")
def dump():
    global top
    drain(.03); msg("dump"); r = drain(.2); m = re.search(r"#LOG STATE\t(.*)", r) or sys.exit("没有回应 %r %r" % (r, errs)); v = m[1].split("\t"); o = dict(state=v[0]); i = 2
    while i < len(v): o[v[i]] = int(v[i + 1]); i += 3 if v[i] == "free" else 2
    top = max(top, o["lua"]); return o
def shot(n): time.sleep(.3); sim("shot %s/%s_%s.ppm" % (OUT, WHO, n))
def is_dark(n): a = stat(); time.sleep(1); b = stat(); s = dump(); check(n, a["light"] == 0 == b["light"] and a["sent"] == b["sent"] and s["dark"] == 1, (a, b, s)); return s
def until(state, t=12):
    end = time.time() + t
    while dump()["state"] != state and time.time() < end: pass
def cut(): p.kill(); p.wait(5); d.close(); start()
def to_settings(): key("m", 1.15); [key("-") for _ in range(3)]; key("m"); [key("m") for _ in range(3)]
def A(): # 手动黑屏
    s = dump(); check("读到电量", s["batt"] == 80 and s["mv"] == 3990 and s["off"] == 2, s); shot("home"); key("m"); shot("focus"); b = s["bright"]
    for side in "+-":
        key(side, .8); s = is_dark("按住 %s 黑屏，不再画，亮度不变" % side); check("亮度没动", s["bright"] == b and s["state"] == "focus", s)
        l0, t0 = s["left"], time.time(); time.sleep(1.5); s = dump(); check("黑着照常计时", abs((l0 - s["left"]) / 1000 - (time.time() - t0)) < .4, s)
        key("m"); s = dump(); check("按一下只亮屏，不暂停", s["state"] == "focus" and not s["dark"] and stat()["light"] > 0, s)
    shot("woken"); key("m"); shot("paused"); key("-", .8); s = is_dark("暂停时也能黑"); check("还在暂停", s["state"] == "paused"); down("m", 1); time.sleep(1.4); down("m", 0); time.sleep(.1); s = dump(); check("亮屏那一下按久了也不会放弃", s["state"] == "paused" and not s["dark"], s)
    key("m"); time.sleep(8); check("看一眼时先亮着", dump()["dark"] == 0); time.sleep(3.5); is_dark("手动黑过，看一眼 10 秒后又黑")
def B(): # 黑着到点
    key("m"); key("-", .8); msg("speed", "300"); until("news"); msg("speed", "1"); time.sleep(.3); s = dump(); check("到点自己亮", s["state"] == "news" and not s["dark"] and stat()["light"] > 0, s); c = sim("pcm %s/d%s.pcm" % (OUT, WHO)); check("也响铃", "plays=0" not in c, c); shot("news")
    for _ in range(4):
        if dump()["state"] == "news": key("m")
    s = dump(); check("进休息", s["state"] == "break", s); shot("break"); key("+", .8); is_dark("休息时也能黑"); msg("speed", "300"); until("rested"); msg("speed", "1"); s = dump(); check("休息完自己亮", not s["dark"], s)
    key("m", 1.15); s = dump(); check("回首页", s["state"] == "home", s); key("m"); key("-", .8); key("m"); key("m"); key("m", 1.15)
    for _ in range(3):
        if dump()["state"] == "news": key("m", 1.15)
    time.sleep(12); s = dump(); check("手动黑过，回首页后不再 10 秒就黑", s["state"] == "home" and not s["dark"], s)
def C(): # 设置
    to_settings(); shot("set"); s = dump(); check("默认 1 分钟", s["off"] == 2, s); key("+"); key("+"); key("+"); s = dump(); check("最大是常亮", s["off"] == 4, s); shot("set_on"); cut(); s = dump(); check("常亮存住了，别的没变", (s["off"], s["vol"], s["kvol"], s["bright"]) == (4, 3, 3, 4), s)
    for want in (3, 2, 1, 1):
        to_settings(); key("-"); a = dump(); cut(); s = dump(); check("选第 %d 项，断电还在" % want, a["off"] == want == s["off"] and s["dur"] == a["dur"] and s["vol"] == 3, (a, s))
    key("m", 1.15); t0 = time.time(); time.sleep(27); check("30 秒前亮着", dump()["dark"] == 0); time.sleep(5); is_dark("30 秒没按键就黑"); sim("battery 3400"); key("-"); check("亮了，标签没换", dump()["dark"] == 0 and time.time() - t0 < 60)
def D(): # 低电、读不到
    sim("battery 3400"); time.sleep(21); s = dump(); check("电量慢慢跟上", 3400 < s["mv"] < 3990 and s["batt"] < 80, s); time.sleep(21); shot("home_low"); s = dump(); sim("battery 0"); time.sleep(21); r = dump(); check("读不到时保留上次的", r["mv"] == s["mv"] and r["batt"] == s["batt"], (s, r))
if __name__ == "__main__":
    if PART:
        start(); xh.install(d, xh.make_pack(W + "/games/" + WHO)); d.ask("#BOOT", "#OK boot"); drain(.4); globals()[PART](); check("没有脚本错误", not errs, errs); print("    %s Lua 最多 %d，最高 %s" % (WHO, top, stat())); p.kill(); os.remove(FLASH); sys.exit(fails > 0)
    run = [(w, k, subprocess.Popen([sys.executable, __file__, OUT, w, k], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)) for w in ("planet",) for k in "ABCD"]; bad = 0
    for w, k, r in run: t = r.communicate()[0]; bad += r.returncode != 0; print("==", w, k, "通过" if not r.returncode else "失败"); print(t, end="")
    print("失败的段:", bad); sys.exit(bad > 0)
