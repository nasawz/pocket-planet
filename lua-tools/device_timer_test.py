"""Walk the installed timer through its screens on the real device (keys sent as messages). Ends by wiping the test progress."""
import os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import xh
log, errors, fails, low = [], [], 0, {}; d = xh.Device(xh.find_port(), log.append)
def drain(t=.2):
    log.extend(d.lines(t)); r = "\n".join(log); errors.extend(re.findall(r"#ERR.*|.*(?:exception|mcause|panic).*", r)); log.clear(); return r
def msg(*a):
    for _ in range(20):
        if d.ask("#MSG " + "\t".join(a), "#(OK msg|BUSY)").group(1) != "BUSY": return
        time.sleep(.1)
def dump():
    drain(.05)
    for _ in range(4):
        msg("dump"); m = re.search(r"#LOG STATE\t(.*)", drain(.4))
        if m: break
    if not m: print("no answer", errors); sys.exit(1)
    n = m[1].split("\t"); o = dict(state=n[0], inside=n[1]); i = 2
    while i < len(n):
        o[n[i]] = int(n[i + 1])
        if n[i] == "free": o["largest"] = int(n[i + 2]); i += 1
        i += 2
    k = o["state"] + ("+" if o["inside"] == "true" else ""); low[k] = min(low.get(k, (9**9,)), (o["free"], o["largest"], o["lua"])); return o
def key(k): msg("key", k); time.sleep(.25)
def check(n, ok, i=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", n, "" if ok else i, flush=True)
def wait(s, t=15):
    e = time.time() + t
    while time.time() < e:
        o = dump()
        if o["state"] == s: return o
        time.sleep(.2)
    return o
def tomato(): key("m"); msg("speed", "600"); o = wait("news"); msg("speed", "1"); return o
drain(.5); s = dump(); print("start", s); had = s["count"] + s["secs"] + s["done"]
if had: print("there is progress on the device already, not touching it"); sys.exit(1)
check("home", s["state"] == "home", s); key("m"); a = dump(); t0 = time.time(); time.sleep(20); b = dump(); t1 = time.time(); drift = (a["left"] - b["left"]) / 1000 - (t1 - t0); check("20 s on the clock", abs(drift) < .3, drift); print("    difference %.3f s" % drift)
key("m"); a = dump(); time.sleep(1); check("pause", dump()["left"] == a["left"] and a["state"] == "paused"); key("m")
msg("speed", "300"); s = wait("news"); msg("speed", "1"); check("first tomato", s["count"] == 1 and s["grow"] == 1500, s); time.sleep(1.5); key("m"); time.sleep(1.5); dump(); key("m"); s = dump(); check("break", s["state"] == "break", s); time.sleep(2); msg("speed", "300"); s = wait("rested"); msg("speed", "1"); check("break over", s["state"] == "rested", s); time.sleep(3); key("hold")
for n in range(2, 13):
    s = tomato(); time.sleep(.6); key("hold")
check("two planets", s["count"] == 12 and s["done"] == 2 and s["secs"] == 18000, s)
key("m"); msg("speed", "60"); time.sleep(6); msg("speed", "1"); s = dump(); d.ask("#STOP", "#OK stop"); drain(.5); d.ask("#BOOT", "#OK boot"); drain(1.5); r = dump(); check("restart in focus", r["state"] == "paused" and r["count"] == 12 and r["done"] == 2 and 0 <= r["left"] - s["left"] < 305000, (s, r)); key("hold"); key("m"); s = dump(); key("hold") if s["state"] != "home" else None
key("hold"); s = dump(); check("star map", s["state"] == "map", s); key("m"); dump(); time.sleep(2); key("m"); s = dump(); check("detail", s["state"] == "detail", s); time.sleep(2); key("m"); key("hold"); key("-"); s = dump(); check("book", s["state"] == "dex", s); time.sleep(1.5); key("m"); key("-"); dump(); time.sleep(1); key("hold"); key("-"); s = dump(); check("badges", s["state"] == "badges", s); time.sleep(1.5); key("m"); key("-"); dump(); time.sleep(1); key("m"); key("hold"); check("home again", dump()["state"] == "home")
for i in range(12): key("hold"); key("m"); key("m"); key("m"); key("hold"); key("-"); key("-"); key("hold"); s = dump()
check("60 screen changes", s["state"] == "home" and not errors, (s, errors)); print("    memory: state (free, largest block, lua)"); [print("   ", k, v) for k, v in sorted(low.items(), key=lambda x: x[1])]
check("no errors", not errors, errors); msg("wipe", "yes"); time.sleep(.5); s = dump(); check("test progress wiped", s["count"] == 0 and s["done"] == 0 and s["secs"] == 0 and s["state"] == "home", s); print("FAILURES", fails); d.close()
