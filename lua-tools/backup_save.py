"""Copy the save from the device to backups/: backup_save.py [name]. Refuses while a focus session runs."""
import os, re, struct, sys, time
W = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, W); import xh
log = []; d = xh.Device(os.environ.get("XH_PORT") or xh.find_port(), log.append); d.ask("#MSG dump", "#(OK msg|BUSY)"); log.extend(d.lines(.8)); s = [l for l in log if "STATE" in l]; print(s[-1] if s else "no timer running"); log.clear()
if s and "\tfocus\t" in s[-1]: sys.exit("正在专注，先不打断")
d.upload(b'local s = load() if s then for i = 1, #s, 40 do print("HEX", (s:sub(i, i + 39):gsub(".", function(c) return string.format("%02x", c:byte()) end))) end end print("HEX END")'); log.extend(d.lines(2)); b = bytes.fromhex("".join(re.findall(r"HEX\t([0-9a-f]+)", "\n".join(log)))); ok = any("HEX END" in l for l in log); d.ask("#BOOT", "#OK boot"); d.close()
if not ok or not b: sys.exit("没有读到存档")
os.makedirs(W + "/backups", exist_ok=True); f = "%s/backups/%s_%s.sav" % (W, sys.argv[1] if len(sys.argv) > 1 else "save", time.strftime("%Y%m%d_%H%M%S")); open(f, "wb").write(b)
print(f, len(b), "字节")
p = 0
while b[p:p + 3] in (b"PL1", b"CK1"):  # 两个番茄钟共用一份存档，一段接一段
    if b[p:p + 3] == b"PL1": v = struct.unpack_from("<3sBBHBiIIHHHHBH", b, p); n = 31 + v[13] * 5; print("  星球：番茄", v[6], "秒数", v[7], "星球", v[13], "当前进度", v[3])
    else: v = struct.unpack_from("<3sBBHIHHHBHHBBBH", b, p); n = struct.calcsize("<3sBBHIHHHBHHBBBH") + v[14] * 2; print("  鸡窝：番茄", v[3], "秒数", v[4], "小鸡", v[14], "没做完的剩", v[10], "秒")
    p += n
if p != len(b): sys.exit("存档没有完整认出来：%d / %d" % (p, len(b)))
