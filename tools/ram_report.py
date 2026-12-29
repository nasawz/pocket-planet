"""Static RAM and flash per library from the last build."""
import re, collections, os
R = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "xiaohong-fbb_ws63/src/output/ws63/acore/ws63-liteos-app/")
s = open(R + "ws63-liteos-app.map", errors="ignore").read(); ram, rom = collections.Counter(), collections.Counter()
for m in re.finditer(r"^ (\.\S+|COMMON)\s+0x0*([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)", s, re.M):
    a, n, lib = int(m[2], 16), int(m[3], 16), re.sub(r"\(.*", "", m[4].split("/")[-1])
    if 0xa00000 <= a < 0xa85f00: ram[lib] += n
    if 0x230000 <= a < 0x470000: rom[lib] += n
h = re.search(r"^\.heap\s+0x0*([0-9a-f]+)", s, re.M); print("system heap starts at", h[1], "->", 0xa85f00 - int(h[1], 16), "bytes")
print("RAM", ram.most_common(9)); print("ROM", rom.most_common(12))
