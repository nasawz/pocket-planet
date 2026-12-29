"""Every key press of the installed timer makes a sound, also when pressed fast: test_keysound.py <out folder>"""
import os, struct, subprocess, sys, time
T = os.path.dirname(os.path.abspath(__file__)); W = os.path.dirname(T); sys.path.insert(0, W); import xh
OUT = sys.argv[1]; p = subprocess.Popen([T + "/sim"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); log = []; d = xh.Device(p.stdout.readline().strip(), log.append); fails = 0
def sim(c): p.stdin.write(c + "\n"); p.stdin.flush(); return p.stdout.readline().strip()
def key(k, hold=.05): n = "-m+".index(k); sim("key %d 1" % n); time.sleep(hold); sim("key %d 0" % n)
def count():
    r = sim("pcm %s/k.pcm" % OUT); b = open(OUT + "/k.pcm", "rb").read(); a = struct.unpack("<%dh" % (len(b) // 2), b); n, last = 0, -9999
    for i, x in enumerate(a):
        if abs(x) > 700: n += i - last > 560; last = i
    return n, r
def check(n, ok, i=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", n, "" if ok else i, flush=True)
time.sleep(.4); xh.install(d, xh.make_pack(W + "/games/planet")); d.ask("#BOOT", "#OK boot"); time.sleep(.8); list(d.lines(.2)); count()
key("+"); time.sleep(1); check("first tap", count()[0] == 1)
for _ in range(10): key("+"); time.sleep(.1); key("-"); time.sleep(.1)
time.sleep(.6); n, r = count(); check("20 fast taps, 20 sounds", n == 20 and "gaps=0" in r, (n, r))
key("m"); time.sleep(1); check("start", count()[0] >= 1); key("m"); time.sleep(.6); check("pause", count()[0] >= 1); key("m", 1.15); time.sleep(.7); check("hold M", count()[0] >= 1); key("m"); time.sleep(.6); count(); time.sleep(7.5); r = count()[1]; key("+"); time.sleep(1); n, r2 = count(); check("after the channel closed", n == 1 and "plays=1" in r2, (r, n, r2))
list(d.lines(.3)); check("no script errors", not any("#ERR" in l for l in log), log[-5:]); print("FAILURES", fails); p.kill(); sys.exit(fails > 0)
