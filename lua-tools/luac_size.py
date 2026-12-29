"""每个函数在设备上大约占多少内存（32 位）。用法：luac_size.py 源码.lua 编译后.luac [前几名]"""
import struct, sys
src = open(sys.argv[1]).read().split("\n"); b = open(sys.argv[2], "rb").read(); p = 4 + 1 + 1 + 6 + 3 + 4 + 4; rows = []
def byte(): global p; p += 1; return b[p - 1]
def size():
    x = 0
    while True:
        c = byte(); x = x << 7 | c & 127
        if c & 128: return x
def text():
    global p; n = size(); p += max(0, n - 1); return n
def fn():
    global p; text(); line = size(); size(); p += 3; n = size(); p += 4 * n; k = size()
    for _ in range(k):
        t = byte()
        if t in (3, 19): p += 4
        elif t in (4, 20): text()
    u = size(); p += 3 * u; kids = size(); at = len(rows); rows.append(None)
    for _ in range(kids): fn()
    n1 = size(); p += n1; n2 = size()
    for _ in range(n2): size(); size()
    for _ in range(size()): text(); size(); size()
    for _ in range(size()): text()
    rows[at] = (72 + 4 * n + 8 * k + 8 * u + 16 + 4 * u + 4 * kids, line, n, k, u)
byte(); fn(); body = rows[1:]; print("%d 个函数，约 %d 字节（不含主程序和字符串）" % (len(body), sum(r[0] for r in body)))
for r in sorted(body, reverse=True)[:int(sys.argv[3]) if len(sys.argv) > 3 else 25]: print("%5d 字节 指令%4d 常量%3d 外部变量%3d  第%d行 %s" % (r[0], r[2], r[3], r[4], r[1], src[r[1] - 1].strip()[:80]))
