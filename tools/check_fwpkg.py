"""查看固件包：分区、地址、校验值。用法: python3 check_fwpkg.py 文件.fwpkg"""
import hashlib, struct, sys
d = open(sys.argv[1], "rb").read(); magic, crc, n, size = struct.unpack_from("<IHHI", d, 0); c = 0
for x in d[6:12 + n * 52]:
    c ^= x << 8
    for _ in range(8): c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
print("格式 %s，头部校验 %s，长度 %s" % ("正确" if magic == 0xEFBEADDF else "不认识", "正确" if c == crc else "错误", "正确" if size == len(d) else "不符")); print("SHA-256", hashlib.sha256(d).hexdigest())
for i in range(n):
    name, off, ln, addr, burn, kind = struct.unpack_from("<32sIIIII", d, 12 + 52 * i)
    print("  %-30s 地址 0x%08x  %8d 字节%s" % (name.rstrip(b"\0").decode(), addr, ln, "  （加载器，只进内存）" if kind == 0 else ""))
