#!/usr/bin/env python3
"""小鸿 Lua 工具：通过 USB 传脚本、发消息、看输出。只用 Python 自带模块。

  ./xh.py run 脚本.lua      上传并运行，显示输出（Ctrl+C 退出，脚本继续跑）
  ./xh.py watch 脚本.lua    每次保存文件就自动上传
  ./xh.py msg 字段1 字段2   给正在运行的脚本发消息
  ./xh.py install 文件夹    把 main.lua 和图片（.xi）存进设备，断电不丢，开机自动运行
  ./xh.py boot             运行已安装的程序（开机时按住 M 键可以跳过它）
  ./xh.py stop             停止脚本，回到默认画面
  ./xh.py log              只看输出
  ./xh.py ping             检查设备是否就绪
可选：-p 串口；-q 出错也不提示（给自动化用）
"""
import base64, fcntl, glob, os, re, select, struct, subprocess, sys, termios, time, zlib

CHUNK = 192
# Shared by every copy of this tool, so two programs never use the serial port at once.
STATE_DIR = os.path.expanduser("~/Library/Caches/xiaohong" if sys.platform == "darwin" else "~/.cache/xiaohong")
CLAUDE_FLAG = os.path.join(STATE_DIR, "claude-on")  # exists while the Claude status screen owns the device


class DeviceError(Exception):
    pass


def find_port():
    ports = glob.glob("/dev/cu.usbserial*") + glob.glob("/dev/cu.wchusbserial*") + glob.glob("/dev/ttyUSB*")
    if len(ports) != 1:
        raise DeviceError("找到 %d 个串口，请用 -p 指定：%s" % (len(ports), " ".join(ports) or "无"))
    return ports[0]


def port_lock(wait):
    os.makedirs(STATE_DIR, exist_ok=True)
    f = open(os.path.join(STATE_DIR, "port.lock"), "w")
    deadline = time.time() + wait
    while True:
        try:
            fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
            return f
        except OSError:
            if time.time() > deadline:
                f.close()
                raise DeviceError("串口正被占用（另一个 xh.py 或正在刷固件）")
            time.sleep(0.05)


def set_claude_flag(on):
    os.makedirs(STATE_DIR, exist_ok=True)
    if on:
        open(CLAUDE_FLAG, "w").close()
    elif os.path.exists(CLAUDE_FLAG):
        os.remove(CLAUDE_FLAG)


class Device:
    def __init__(self, port, on_line=None, wait=5):
        self.on_line = on_line or (lambda s: None)
        self.lock = port_lock(wait)
        try:
            self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        except OSError as e:
            self.lock.close()
            raise DeviceError("打不开串口 %s：%s" % (port, e.strerror))
        a = termios.tcgetattr(self.fd)
        a[0] = a[1] = a[3] = 0
        a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        a[4] = a[5] = termios.B115200
        termios.tcsetattr(self.fd, termios.TCSANOW, a)
        self.buf = b""

    def close(self):
        os.close(self.fd)
        self.lock.close()

    def send(self, line):
        data = line.encode() + b"\n"
        while data:
            select.select([], [self.fd], [], 1)
            data = data[os.write(self.fd, data):]

    def lines(self, timeout):
        """Yield complete lines until timeout seconds pass."""
        end = time.time() + timeout
        while True:
            while b"\n" in self.buf:
                raw, self.buf = self.buf.split(b"\n", 1)
                yield raw.decode("utf-8", "replace").strip("\r")
            left = end - time.time()
            if left <= 0:
                return
            if select.select([self.fd], [], [], left)[0]:
                try:
                    self.buf += os.read(self.fd, 4096)
                except BlockingIOError:
                    pass

    def ask(self, line, pattern, timeout=1.0, tries=3):
        """Send a line and wait for a reply. System logs may share a line with it."""
        for _ in range(tries):
            self.send(line)
            for got in self.lines(timeout):
                m = re.search(pattern, got)
                if m:
                    return m
                self.on_line(got)
        raise DeviceError("设备没有回应。确认已刷入 Lua 版固件、电源打开、USB 连好")

    def upload(self, code):
        if not code.strip():
            raise DeviceError("脚本是空的")
        for _ in range(3):
            self.send("")  # end any half-received line
            m = self.ask("#BEGIN %d %08x" % (len(code), zlib.crc32(code)), r"#(OK 0|TOOBIG|NOMEM)\b")
            if m.group(1) != "OK 0":
                raise DeviceError("脚本太大（上限 24 KB）" if m.group(1) == "TOOBIG" else "设备内存不够，请先 stop 再试")
            off = 0
            while off < len(code):
                part = base64.b64encode(code[off:off + CHUNK]).decode()
                m = self.ask("#D %d %s" % (off, part), r"#(OK|NAK) (\d+)")
                if m.group(1) == "NAK" and int(m.group(2)) == 0 and off > 0:
                    break  # the device lost the upload: start over
                off = int(m.group(2))
            else:
                if self.ask("#RUN", r"#RUN (ok|bad)").group(1) == "ok":
                    return
        raise DeviceError("传输校验失败，请重试")


def make_pack(folder):
    """main.lua plus *.xi files -> one blob, see xh_store.c"""
    files = []
    for name in sorted(os.listdir(folder)):
        base, ext = os.path.splitext(name)
        if name in ("main.lua", "main.luac") or (ext == ".xi" and not name.startswith(".")):
            key = (base if ext == ".xi" else name).encode()
            if len(key) > 15:
                raise DeviceError("文件名太长（最多 15 个字母）：" + name)
            with open(os.path.join(folder, name), "rb") as f:
                files.append((key, f.read()))
    if not any(k.startswith(b"main.lua") for k, _ in files):
        raise DeviceError("文件夹里没有 main.lua 或 main.luac")
    table, data, off = b"", b"", 8 + 24 * len(files)
    for key, body in files:
        table += struct.pack("<16sII", key, off + len(data), len(body))
        data += body + b"\0" * (-len(body) % 4)
    return b"XHPK" + struct.pack("<I", len(files)) + table + data


def install(dev, pack, progress=lambda done, total: None):
    dev.ask("#STOP", r"#OK stop")
    list(dev.lines(0.3))
    m = dev.ask("#FBEGIN %d %08x" % (len(pack), zlib.crc32(pack)), r"#(OK 0|BUSY|TOOBIG|FAIL)\b", timeout=3)
    if m.group(1) != "OK 0":
        raise DeviceError({"TOOBIG": "内容太大（上限 308 KB）", "BUSY": "设备忙，请重试"}.get(m.group(1), "设备写入失败"))
    off = 0
    while off < len(pack):
        m = dev.ask("#F %d %s" % (off, base64.b64encode(pack[off:off + 240]).decode()), r"#(OK|NAK) (\d+)", timeout=2)
        got = int(m.group(2))
        if m.group(1) == "NAK" and got == 0 and off > 0:
            raise DeviceError("设备写入中断，请重新安装")
        off = got
        progress(off, len(pack))
    try:
        end = dev.ask("#FEND", r"#FEND (ok|bad)", timeout=5, tries=1).group(1)
    except DeviceError:
        raise DeviceError("数据已传完，但设备在最后确认时没有回应，安装没有完成")
    if end != "ok":
        raise DeviceError("写入后校验失败，请重新安装")


def show(line):
    m = re.search(r"#(LOG|ERR) ?(.*)", line)
    if m:
        print(("脚本出错：" if m.group(1) == "ERR" else "") + m.group(2), flush=True)


def follow(dev, seconds=None):
    end = time.time() + seconds if seconds else None
    while end is None or time.time() < end:
        for line in dev.lines(0.5):
            show(line)


def main(args):
    port, quiet = None, False
    while args and args[0].startswith("-"):
        flag = args.pop(0)
        if flag == "-p" and args:
            port = args.pop(0)
        elif flag == "-q":
            quiet = True
        else:
            print(__doc__)
            return 0 if flag in ("-h", "--help") else 2
    cmd = args.pop(0) if args else ""
    if cmd == "with-lock" and args:  # used by flash.sh: keep everyone else off the port
        try:
            held = port_lock(5)
        except DeviceError as e:
            print(e, file=sys.stderr)
            return 1
        try:
            return subprocess.call(args)
        except KeyboardInterrupt:
            return 130
        finally:
            held.close()
    if cmd not in ("run", "watch", "install", "boot", "msg", "stop", "log", "ping") or (cmd in ("run", "watch", "install") and len(args) != 1) \
            or (cmd == "msg" and not args):
        print(__doc__)
        return 2
    if cmd in ("run", "watch", "install", "boot", "stop"):  # another script takes over the screen
        set_claude_flag(False)
    try:
        if cmd == "watch":
            last = None
            print("保存文件就会自动上传，Ctrl+C 退出")
            while True:
                stamp = os.stat(args[0]).st_mtime_ns
                if stamp != last:
                    last = stamp
                    dev = Device(port or find_port(), show)
                    try:
                        start = time.time()
                        with open(args[0], "rb") as f:
                            dev.upload(f.read())
                        print("已上传，用时 %.1f 秒" % (time.time() - start), flush=True)
                        follow(dev, 1.5)
                    except DeviceError as e:
                        print(e, flush=True)
                    finally:
                        dev.close()  # leave the port free for "msg" between uploads
                time.sleep(0.2)
        dev = Device(port or find_port(), show)
        if cmd == "run":
            start = time.time()
            with open(args[0], "rb") as f:
                dev.upload(f.read())
            print("已上传，用时 %.1f 秒。下面是脚本输出，Ctrl+C 退出" % (time.time() - start), flush=True)
            follow(dev)
        elif cmd == "msg":
            text = "\t".join(re.sub(r"[\r\n\t]+", " ", a) for a in args)
            text = text.encode()[:250].decode("utf-8", "ignore")
            if dev.ask("#MSG " + text, r"#(OK msg|BUSY)").group(1) == "BUSY":
                raise DeviceError("设备忙，消息没有收下")
        elif cmd == "install":
            pack, start = make_pack(args[0]), time.time()
            install(dev, pack, lambda a, b: print("\r写入 %d%%" % (a * 100 // b), end="", flush=True))
            dev.ask("#BOOT", r"#OK boot")
            print("\r已安装 %d KB，用时 %.0f 秒，正在运行" % (len(pack) // 1024, time.time() - start))
            for line in dev.lines(1.5):
                show(line)
        elif cmd == "boot":
            if dev.ask("#BOOT", r"#OK (boot|none)").group(1) == "none":
                raise DeviceError("设备里还没有安装程序")
        elif cmd == "stop":
            dev.ask("#STOP", r"#OK stop")
        elif cmd == "ping":
            m = dev.ask("#PING", r"#PONG xh-lua (\d+) mem (\d+)")
            print("设备就绪，Lua 已用内存 %d 字节" % int(m.group(2)))
        else:
            follow(dev)
    except KeyboardInterrupt:
        print()
    except (DeviceError, OSError) as e:
        if not quiet:
            print(e, file=sys.stderr)
        return 0 if quiet else 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
