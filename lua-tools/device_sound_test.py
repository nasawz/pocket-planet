"""Ring the bells on the real device and show the conversation with the voice chip. Does not touch progress."""
import os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import xh
log = []; d = xh.Device(xh.find_port(), log.append)
def msg(*a, t=.4):
    for _ in range(30):
        if d.ask("#MSG " + "\t".join(a), "#(OK msg|BUSY)").group(1) != "BUSY": break
        time.sleep(.1)
    log.extend(d.lines(t)); r = "\n".join(log); log.clear(); return r
print(msg("dump", t=.6))
for k, t in (("focus", 4), ("rest", 3.4), ("planet", 5)):
    print("==", k); msg("ring", k); time.sleep(t); r = msg("sound", t=.8); print(r.split("SOUND", 1)[-1] if k == "focus" else "\n".join(r.split("\n")[-8:]), flush=True)
print(msg("dump", t=.6)); d.close()
