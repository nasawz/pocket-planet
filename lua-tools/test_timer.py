"""The timer (games/planet) on the simulator, installed and driven like on the device. Usage: test_timer.py <out folder>"""
import os, re, struct, subprocess, sys, time
T = os.path.dirname(os.path.abspath(__file__)); W = os.path.dirname(T); sys.path.insert(0, W); sys.dont_write_bytecode = True
import xh
OUT = sys.argv[1]; F = OUT + "/flash_%d.bin" % os.getpid(); log, errors, fails, shots = [], [], 0, []
def check(n, ok, i=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", n, "" if ok else repr(i)[-400:], flush=True)
def start():
    global p, d; p = subprocess.Popen([os.environ.get("XH_SIM", T + "/sim"), F], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); d = xh.Device(p.stdout.readline().strip(), log.append); drain(.5)
def drain(t=.2):
    log.extend(d.lines(t)); r = "\n".join(log); errors.extend(re.findall(r"#ERR.*", r)); log.clear(); return r
def sim(c): p.stdin.write(c + "\n"); p.stdin.flush(); return p.stdout.readline().strip()
def cut(): p.kill(); p.wait(5); d.close()  # power off without warning
def key(k, hold=0.08): n = "-m+".index(k); sim("key %d 1" % n); time.sleep(hold); sim("key %d 0" % n); time.sleep(.12)
def msg(*a): d.ask("#MSG " + "\t".join(a), "#OK msg")
def dump():
    drain(.05); msg("dump"); r = drain(.25); m = re.search(r"#LOG STATE\t(.*)", r)
    if not m: raise SystemExit("no dump: %r %r" % (r, errors))
    v = m[1].split("\t"); o = dict(state=v[0], inside=v[1] == "true"); it = iter(v[2:]); o.update((k, int(next(it))) for k in it if k != "free") if False else None
    n = v[2:]; i = 0
    while i < len(n):
        if n[i] == "free": o["free"] = int(n[i + 1]); i += 3
        else: o[n[i]] = int(n[i + 1]); i += 2
    return o
def shot(n): time.sleep(.25); sim("shot %s/%02d_%s.ppm" % (OUT, len(shots), n)); shots.append(n)
def wait(state, t=8):
    end = time.time() + t
    while time.time() < end:
        s = dump()
        if s["state"] == state: return s
    return dump()
if os.path.exists(F): os.remove(F)
start(); xh.install(d, xh.make_pack(W + "/games/planet")); d.ask("#BOOT", "#OK boot"); drain(.5); s = dump(); check("starts at home", s["state"] == "home" and s["count"] == 0, s); shot("home")
key("+"); shot("home50"); key("-"); key("m"); s = dump(); check("M starts 25 minutes", s["state"] == "focus" and 1490000 < s["left"] <= 1500000, s); shot("focus_start")
t0, l0 = time.time(), dump()["left"]; time.sleep(3); l1 = dump()["left"]; check("clock runs true", abs((l0 - l1) / 1000 - (time.time() - t0)) < .5, (l0, l1))
key("m"); a = dump(); time.sleep(1); b = dump(); check("pause", a["state"] == "paused" and a["left"] == b["left"], (a, b)); shot("paused"); key("m")
msg("speed", "120"); time.sleep(4.4); msg("speed", "1"); s = dump(); shot("focus_later"); cut(); start(); r = dump(); check("power cut in focus", r["state"] == "paused" and 0 <= r["left"] - s["left"] <= 302000, (s, r)); shot("resumed")
key("m"); msg("speed", "300"); s = wait("news"); msg("speed", "1"); time.sleep(3.2); c = sim("pcm %s/focus.pcm" % OUT); check("bell when the time is up", int(c.split("samples=")[1].split()[0]) > 41000 and "gaps=0 volume=4" in c, c); check("one tomato", s["count"] == 1 and s["grow"] == 1500 and s["secs"] == 1500 and s["badges"] == 1, s); shot("news_stage"); key("m"); shot("news_badge"); key("m"); s = dump(); check("break", s["state"] == "break" and s["left"] <= 300000, s); shot("break")
msg("speed", "300"); wait("rested"); msg("speed", "1"); shot("rested"); time.sleep(2.4); c = sim("pcm %s/rest.pcm" % OUT); check("bell after the break", int(c.split("samples=")[1].split()[0]) > 30000 and "gaps=0" in c, c); time.sleep(29.5); c = sim("pcm %s/rest2.pcm" % OUT); check("rings again after 30 s", "plays=1" in c and "gaps=0" in c, c); key("m", 1.2); s = dump(); check("hold goes home", s["state"] == "home"); sim("key 2 1"); time.sleep(.75); sim("key 2 0"); shot("volume"); s2 = dump(); check("holding + at home changes the volume only", s2["vol"] == 4 and s2["dur"] == s["dur"], s2); sim("key 0 1"); time.sleep(2.9); sim("key 0 0"); s2 = dump(); check("down to silent", s2["vol"] == 0 and s2["dur"] == s["dur"], s2); time.sleep(2.2); sim("pcm %s/x.pcm" % OUT); msg("ring", "focus"); time.sleep(.5); c = sim("pcm %s/x.pcm" % OUT); check("silent means silent", "plays=0" in c, c); msg("vol", "2"); shot("home_after_volume")
key("m"); msg("speed", "300"); time.sleep(.5); msg("speed", "1"); s = dump(); key("m", 1.2); s = dump(); check("give up under 5 min" if s["secs"] == 1500 else "give up", s["state"] == "news", s); shot("news_short"); key("m"); check("back home", dump()["state"] == "home")
def tomato():
    key("m"); msg("speed", "600"); s = wait("news", 12); msg("speed", "1"); return s
for i in range(40):
    s = tomato()
    if s["done"] == 1: break
    key("m", 1.2)
check("first planet", s["done"] == 1 and s["dex"] >= 1 and s["badges"] & 2, s); shot("news_planet"); key("m", 1.2)
# a well-used save: written with the same layout the script reads
seeds = [((i * 2654435761) + 12345) & 0xffffffff for i in range(40)]
HEAD = "<3sBBHBIIIHHHHBH"
code = "save(%s) print('saved')" % ("'" + "".join("\\x%02x" % c for c in struct.pack(HEAD, b"PL1", 2, 4, 6600, 4, 4243, 251, 366600, 2, 7, 0b1111, 0, 0, 40) + b"".join(struct.pack("<IB", v, 5 + i % 3) for i, v in enumerate(seeds))) + "'")
d.upload(code.encode()); check("save from a script", "saved" in drain(.4)); cut(); start(); s = dump(); check("volume kept, or default for an old save", s["vol"] == 3, s); check("40 planets load", s["done"] == 40 and s["count"] == 251 and s["dex"] >= 12, s); shot("home_40")
key("m", 1.2); s = dump(); check("star map tab", s["state"] == "map" and not s["inside"] and s["sel"] == 39, s); shot("tab_map"); key("-"); s = dump(); check("one press to the book", s["state"] == "dex", s); shot("tab_dex"); key("-"); check("two presses to badges", dump()["state"] == "badges"); shot("tab_badges"); key("-"); check("three presses to settings", dump()["state"] == "set"); shot("tab_set"); key("m"); shot("in_set"); key("-"); key("-"); key("m"); key("+"); s = dump(); check("bell and key volume are separate", s["vol"] == 1 and s["kvol"] == 4, s); shot("in_set2"); key("m"); key("-"); s = dump(); check("brightness", s["bright"] == 3, s); key("+"); key("m"); key("m"); [key("-") for _ in range(3)]; s = dump(); check("bell off, keys on", s["vol"] == 0 and s["kvol"] == 4, s); shot("in_set_muted"); sim("pcm %s/x.pcm" % OUT); msg("ring", "focus"); time.sleep(.6); import array; a = array.array("h", open(OUT + "/x.pcm", "rb").read()); sim("pcm %s/y.pcm" % OUT); b = array.array("h", open(OUT + "/y.pcm", "rb").read()); check("no bell when it is off", max(map(abs, b), default=0) < 50, max(map(abs, b), default=0)); [key("+") for _ in range(3)]; key("m", 1.2); key("-")
key("m"); shot("in_map"); key("+"); check("one step", dump()["sel"] == 38); sim("key 2 1"); time.sleep(.75); sim("key 2 0"); time.sleep(.3); s = dump(); check("holding flips one page", s["sel"] == 32, s); shot("in_map_page"); key("m"); s = dump(); check("detail", s["state"] == "detail" and s["sel"] == 32, s); shot("detail"); key("-"); shot("detail2"); key("m"); check("back in the map", dump()["sel"] == 33); key("m", 1.2); key("-"); key("m"); shot("in_dex"); key("-"); key("-"); shot("in_dex2")
sim("key 0 1"); time.sleep(.75); sim("key 0 0"); time.sleep(.4); shot("in_dex_wonders"); key("m"); s = dump(); key("m", 1.2) if s["state"] == "detail" else None; key("m", 1.2); s = dump(); check("book tab again", s["state"] == "dex" and not s["inside"], s); key("-"); key("m"); key("-"); shot("in_badges"); key("m"); key("m", 1.2); check("home again", dump()["state"] == "home")
low = min(dump()["free"] for _ in range(2)); s = dump(); heap = sim("stat"); print("    Lua", s["lua"], "bytes;", heap)
for i in range(3): s = tomato(); key("m", 1.2)
check("tomatoes after reload", s["count"] == 254 and s["done"] == 41, s)
import random; random.seed(7)
for i in range(120):
    k = random.choice("-m+m"); key(k, random.choice([.05, .05, .05, .6, 1.1]))
    if i % 20 == 0: msg("speed", random.choice(["1", "600"]))
s = dump(); check("random keys", not errors, errors); msg("speed", "1"); print("    after random keys", s)
cut(); start(); r = dump(); check("everything kept", r["count"] == s["count"] and r["done"] == s["done"], (s, r)); other = OUT + "/other_app"; os.makedirs(other, exist_ok=True); open(other + "/main.lua", "w").write("while true do sleep(1000) end"); xh.install(d, xh.make_pack(other)); xh.install(d, xh.make_pack(W + "/games/planet")); d.ask("#BOOT", "#OK boot"); drain(.4); r2 = dump(); check("save survives another game", r2["count"] == r["count"] and r2["done"] == r["done"], (r, r2))
check("no script errors", not errors, errors); print("FAILURES:", fails); p.kill(); sys.exit(fails > 0)
