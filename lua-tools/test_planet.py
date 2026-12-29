"""Planet functions on the simulator: python3 lua-tools/test_planet.py <out folder>"""
import subprocess, sys, time, os
T = os.path.dirname(os.path.abspath(__file__)); W = os.path.dirname(T); sys.path.insert(0, W)
import xh
OUT = sys.argv[1]; p = subprocess.Popen([T + "/sim"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); port = p.stdout.readline().strip()
def sim(c): p.stdin.write(c + "\n"); p.stdin.flush(); return p.stdout.readline().strip()
log = []; d = xh.Device(port, log.append); fails = 0
def drain(t=.3, until=None):
    for l in d.lines(t):
        log.append(l)
        if until and until in l: break
    r = "\n".join(log); log.clear(); return r
def run(code, t=.3, until=None): d.upload(code.encode()); return drain(t, until)
def check(n, ok, info=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", n, "" if ok else info)
heap = lambda: int(sim("stat").split("heap=")[1].split()[0])
time.sleep(.4); drain()
r = run("local p=planet(5) screen.planet(p,120,120,43,0,6) print('ok', pcall(screen.planet, p, 0,0,99,0,0)) print(pcall(screen.planet, p,0,0,20,0/0,1)) print(pcall(screen.planet, p,0,0,20,0,7)) print(pcall(screen.planet, 5,0,0,20,0,1)) print(select('#', sysmem()))"); check("arguments", "半径范围" in r and "角度太大" in r and "生长范围" in r and "planet expected" in r and "#LOG 2" in r and "#ERR" not in r, r)
r = run("for i=1,60 do local p=planet(i*7919) for _,c in ipairs{{-30,-30},{239,239},{120,-80},{400,10}} do screen.planet(p,c[1],c[2],60,i/7,i%7,4) screen.planet(p,c[1],c[2],3,-i/7,i%7,1,true) end sleep(1) end print('edges')", 30, "edges"); check("60 planets off the edges", "edges" in r and "#ERR" not in r, r)
r = run("for i=1,40 do local p=planet(i,16+i*4) screen.planet(p,120,120,20,i,6) sleep(1) end print('sizes')", 30, "sizes"); check("texture sizes", "sizes" in r and "#ERR" not in r, r)
run("print(1)"); base = heap(); r = run("for i=1,30 do planet(i) collectgarbage() sleep(1) end print('gc')", 30, "gc"); run("print(1)"); check("no leak", "gc" in r and abs(heap() - base) < 3000, (base, heap()))
r = run(open(W + "/examples/planet_bench.lua").read(), 40, "BENCH DONE"); sim("shot %s/bench.ppm" % OUT); check("bench script", "BENCH DONE" in r and "#ERR" not in r and r.count("BIG ") == 11, r); print("\n".join(l for l in r.split("\n") if "MEM" in l or "SPIN" in l or "SMALL" in l))
print(fails, "failures"); p.stdin.write("quit\n"); p.stdin.flush(); sys.exit(fails > 0)
