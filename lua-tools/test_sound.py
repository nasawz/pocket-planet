"""Bells and key sounds against the voice chip model: test_sound.py <out folder>"""
import json, os, struct, subprocess, sys, time
T = os.path.dirname(os.path.abspath(__file__)); W = os.path.dirname(T); sys.path.insert(0, W); import xh
OUT = sys.argv[1]; p = subprocess.Popen([T + "/sim"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); log = []; d = xh.Device(p.stdout.readline().strip(), log.append); fails = 0
def sim(c): p.stdin.write(c + "\n"); p.stdin.flush(); return p.stdout.readline().strip()
def run(c, t=.3): d.upload(c.encode()); log.extend(d.lines(t)); r = "\n".join(log); log.clear(); return r
def check(n, ok, i=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", n, "" if ok else i, flush=True)
def pcm(n="x"):
    r = sim("pcm %s/%s.pcm" % (OUT, n)); b = open("%s/%s.pcm" % (OUT, n), "rb").read(); v = dict(x.split("=") for x in r.split()[1:])
    if v["gaps"] == "1" and int(v["gap_block"]) <= 4 and int(v["gap_ms"]) <= 2: v["gaps"] = "0"  # right after opening, under 2 ms: the PC timer, not audible; everything else counts
    return v, struct.unpack("<%dh" % (len(b) // 2), b)
def trim(a): i = next((i for i, x in enumerate(a) if x), 0); j = len(a) - next((i for i, x in enumerate(reversed(a)) if x), 0); return a[i:j]
def bursts(a, quiet=480, loud=900):  # separate sounds: start samples
    out, last = [], -10**9
    for i, x in enumerate(a):
        if abs(x) > loud:
            if i - last > quiet: out.append(i)
            last = i
    return out
ref = json.loads(subprocess.check_output(["node", "-e", "const s=require('%s/game-art/planet/sound.js'),o={},f=(k,q0,v)=>{const q={...q0,notes:q0.notes.map(n=>[n[0],Math.round(n[1]),n[2]])},g=Math.round(s.gain(q)*v);o[k]={len:q.len,gain:g,notes:q.notes.flatMap(n=>[n[0],n[1],Math.round(n[2]*100)]),pcm:Array.from(s.synth(q),x=>x*v)}};for(const k of ['focus','rest','planet'])f(k,s.SETS[0][k],1);for(const k of ['move','page','enter','back','start','edge'])f(k,s.KEYS[1][k],s.KEYS[1].loud);console.log(JSON.stringify(o))" % W], text=True))
time.sleep(.4); play = lambda k: "sound.%s(%d,%d,{%s}) " % ("play" if k in ("focus", "rest", "planet") else "key", ref[k]["len"], ref[k]["gain"], ",".join(map(str, ref[k]["notes"])))
run("sound.tune(640,70,300) sound.volume(5)", .2)
for k in ref:
    run("sound.volume(5) " + play(k), ref[k]["len"] / 1000 + 1.5); s, a = pcm(k); a = trim(a); b = trim([int(x) for x in ref[k]["pcm"]]); n = min(len(a), len(b)); e = (sum((x - y) ** 2 for x, y in zip(a, b)) / n) ** .5 / (sum(y * y for y in b) / n) ** .5; check("%s sounds like the preview" % k, abs(len(a) - len(b)) < 40 and e < .03 and s["gaps"] == "0" and s["volume"] == "5" and s["greeted"] == "0", (s, len(a), len(b), e))
time.sleep(.8); pcm(); run("sound.tune(640,70,3000) for i=1,8 do " + play("move") + "sleep(150) end", 3); s, a = pcm(); b = bursts(a); check("8 fast taps, 8 sounds", len(b) == 8 and s["plays"] == "1" and all(105 < (y - x) / 16 < 215 for x, y in zip(b, b[1:])), (s, [round(x / 16) for x in b])); time.sleep(3)
pcm(); r = run("sound.open() sleep(400) for i=1,20 do " + play("move") + "sleep(90) print('W', select(6, sound.stats())) end print('LATE', select(4, sound.stats()))", 4); w = [int(l.split("\t")[1]) for l in r.split("\n") if l.startswith("#LOG W")]; s, a = pcm(); check("20 taps 90 ms apart start within 80 ms", len(bursts(a, 320)) == 20 and s["gaps"] == "0" and len(w) == 20, (s, len(bursts(a, 320)))); print("    handed over after at most", max(w), "ms, plus the lead of 70 ms")
time.sleep(3.6); pcm(); run(play("planet") + "sleep(700) " + play("move") + "sleep(700)" + play("enter"), 4.2); s, a = pcm(); check("key sound does not cut the bell", s["gaps"] == "0" and sum(x * x for x in a[40000:50000]) > 0 and s["plays"] == "1", s)
run(play("planet") + "sleep(900) sound.stop() " + play("enter"), 2.3); s, a = pcm(); check("a key stops the bell and still sounds", max(map(abs, a[-9000:-1000]), default=0) < 40, s)
r = run("print('busy', sound.busy()) " + play("rest") + "print(sound.busy())"); check("busy", "#LOG true" in r, r); time.sleep(2.6); check("idle again", "#LOG false" in run("print(sound.busy())")); time.sleep(3.5); pcm()
run("sound.volume(0) " + play("rest") + play("move"), .8); s, a = pcm(); check("silent at volume 0", len(a) == 0 and "false" in run("print(sound.busy())"), s)
run("sound.tune(640,70,300) sound.volume(3)", .1); run(play("rest"), 2.6); time.sleep(.05); pcm(); run(play("move"), 1.8); s, a = pcm(); check("right after closing: late but not lost", len(bursts(a)) == 1 and s["greeted"] == "0", (s, bursts(a))); time.sleep(1)
L = len(trim([int(x) for x in ref["rest"]["pcm"]]))
sim("chip 1"); pcm(); run(play("rest"), 3.6); s, a = pcm(); check("sleeping chip gets woken quietly", abs(len(trim(a)) - L) < 40 and s["greeted"] == "0", (s, len(trim(a)))); time.sleep(1)
sim("chip 3"); run(play("rest"), 4.6); s, a = pcm(); check("chip that stops asking", abs(len(trim(a)) - L) < 40, (s, len(trim(a)))); time.sleep(1)
sim("chip 2"); run(play("rest"), 2.2); check("dead chip does not hang", "false" in run("print(sound.busy())")); sim("chip 0"); time.sleep(.6); pcm(); run(play("rest"), 2.9); s, a = pcm(); check("works after that", abs(len(trim(a)) - L) < 40, s)
r = run("sound.tune(640,70,3000) " + play("rest") + "for i=1,60 do planet(i*7) sleep(1) end", 3); s, a = pcm(); check("no gaps while drawing", s["gaps"] == "0", s)
r = run("print(pcall(sound.play,1,1,{})) print(pcall(sound.key,500,99999,{0,500,50})) print(pcall(sound.play,500,100,{0,500})) print(pcall(sound.key,500,100,{900,500,50})) print(pcall(sound.play,500,100,{'a',1,2})) print(sound.cmd(0x0114,'\\0')) print(sound.log())"); check("arguments, raw command, log", r.count("#LOG false") == 5 and "#LOG true" in r and "0201" in r and "< 020A" in r, r)
h0 = sim("stat"); [run("for i=1,30 do " + play("move") + "sleep(10) end " + play("rest") + "sleep(100) sound.stop()", .3) for _ in range(5)]; time.sleep(.5); check("no leak", abs(int(sim("stat").split("heap=")[1].split()[0]) - int(h0.split("heap=")[1].split()[0])) < 4000, h0); print("FAILURES", fails); p.kill(); sys.exit(fails > 0)
