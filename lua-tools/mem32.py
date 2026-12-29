"""Peak and steady Lua memory of a pack: mem32.py <sim> <pack folder>"""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import xh
p = subprocess.Popen([sys.argv[1]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); d = xh.Device(p.stdout.readline().strip(), print)
def stat(): p.stdin.write("stat\n"); p.stdin.flush(); return p.stdout.readline().strip()
xh.install(d, xh.make_pack(sys.argv[2])); d.ask("#STOP", "#OK stop"); [print(l) for l in d.lines(.5)]; print("before", stat()); d.ask("#BOOT", "#OK boot"); [print(l) for l in d.lines(2)]; print("after ", stat()); print(d.ask("#PING", r"mem (\d+)").group(1), "bytes used by Lua"); p.kill()
