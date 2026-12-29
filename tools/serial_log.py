"""只读地看串口日志（115200），不发送任何数据。用法: python3 serial_log.py [秒数，默认 30]"""
import os, sys, time; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")); sys.dont_write_bytecode = True; import xh
d = xh.Device(xh.find_port())
try:
    for line in d.lines(float(sys.argv[1]) if len(sys.argv) > 1 else 30): print(line, flush=True)
except KeyboardInterrupt: pass
d.close()
