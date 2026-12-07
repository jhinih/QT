# -*- coding: utf-8 -*-
"""
实验四 · 多线程聊天室 —— 独立端到端验证脚本（Python 标准库，不依赖 Qt）

用途：用一个「独立的、非 Qt 的」客户端去连接真实运行的 ChatServer.exe
      （GUI 模式，--auto-start 启动），验证服务器对外协议与 Qt 客户端完全互通，
      从第三方视角交叉验证广播、登录、私聊、用户列表、连续快发等行为。

用法：
    1) 先启动服务器：  ChatServer.exe --auto-start 8888
    2) 再运行本脚本：  python tools/verify_e2e.py [host] [port]
       （默认 127.0.0.1:8888）

协议与 common/Protocol.h 完全一致：
    [4 字节大端长度 N][N 字节 UTF-8 JSON]
"""
import json
import socket
import struct
import sys
import time

HOST = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 8888


class Client:
    def __init__(self, name):
        self.name = name
        self.sock = socket.create_connection((HOST, PORT), timeout=5)
        self.buf = b""
        self.frames = []

    def send(self, obj):
        payload = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.sock.sendall(struct.pack(">I", len(payload)) + payload)

    def login(self):
        self.send({"type": "login", "from": self.name})

    def pump(self, wait=0.35):
        """在 wait 秒内收集所有到达的帧（处理粘包/半包）"""
        self.sock.settimeout(wait)
        end = time.time() + wait
        while time.time() < end:
            try:
                chunk = self.sock.recv(65536)
                if not chunk:
                    break
                self.buf += chunk
            except socket.timeout:
                break
        while len(self.buf) >= 4:
            n = struct.unpack(">I", self.buf[:4])[0]
            if len(self.buf) < 4 + n:
                break
            self.frames.append(json.loads(self.buf[4:4 + n].decode("utf-8")))
            self.buf = self.buf[4 + n:]

    def of(self, t):
        return [f for f in self.frames if f.get("type") == t]

    def clear(self):
        self.frames.clear()

    def close(self):
        self.sock.close()


def main():
    print("=" * 74)
    print("  实验四 · 多线程聊天室  独立端到端验证（Python 客户端 ↔ Qt 服务器）")
    print("  目标：%s:%d" % (HOST, PORT))
    print("=" * 74)

    total, passed = 0, 0

    def check(title, ok, detail):
        nonlocal total, passed
        total += 1
        if ok:
            passed += 1
        print("  [%s] %s" % ("PASS" if ok else "FAIL", title))
        print("         %s" % detail)

    try:
        a = Client("PyAlice")
        b = Client("PyBob")
        c = Client("PyCarol")
    except OSError as e:
        print("  连接服务器失败：%s" % e)
        print("  请先运行：ChatServer.exe --auto-start %d" % PORT)
        return 2

    clients = [a, b, c]
    for cl in clients:
        cl.login()
    for cl in clients:
        cl.pump(0.5)

    # 1) 三端登录 + 用户列表一致
    lists = [cl.of("userlist")[-1]["users"] if cl.of("userlist") else [] for cl in clients]
    same = lists[0] == lists[1] == lists[2] and sorted(lists[0]) == ["PyAlice", "PyBob", "PyCarol"]
    welcomes = [len(cl.of("welcome")) for cl in clients]
    check("3 个独立客户端登录，在线列表一致",
          same and all(w == 1 for w in welcomes),
          "welcome 次数 = %s；在线列表 = %s；三端一致：%s"
          % (welcomes, lists[0], "是" if same else "否"))

    # 2) 广播不重不漏
    for cl in clients:
        cl.clear()
    a.send({"type": "chat", "from": "PyAlice", "text": "来自 Python 客户端的广播", "time": "00:00:00"})
    for cl in clients:
        cl.pump(0.5)
    cnt = [len(cl.of("chat")) for cl in clients]
    check("广播恰好送达每端 1 次",
          cnt == [1, 1, 1] and all(cl.of("chat")[0]["text"] == "来自 Python 客户端的广播" for cl in clients),
          "三端收到条数 = %s；正文一致：是" % cnt)

    # 3) 私聊仅双方可见
    for cl in clients:
        cl.clear()
    b.send({"type": "private", "from": "PyBob", "to": "PyCarol",
            "text": "私聊测试", "time": "00:00:00"})
    for cl in clients:
        cl.pump(0.5)
    p = [len(cl.of("private")) for cl in clients]
    check("私聊仅发送者与目标可见", p == [0, 1, 1],
          "PyAlice / PyBob / PyCarol 收到私聊条数 = %s" % p)

    # 4) 连续快发 50 条，验证粘包/半包与顺序
    for cl in clients:
        cl.clear()
    N = 50
    for i in range(1, N + 1):
        a.send({"type": "chat", "from": "PyAlice", "text": "PY-%d" % i, "time": "00:00:00"})
    for cl in clients:
        cl.pump(1.2)
    texts = [f["text"] for f in b.of("chat") if str(f.get("text", "")).startswith("PY-")]
    seq_ok = texts == ["PY-%d" % i for i in range(1, N + 1)]
    check("连续快发 50 条有序、无丢失无重复", seq_ok,
          "PyBob 实收 %d 条；序号 1..%d 校验：%s" % (len(texts), N, "全部正确" if seq_ok else "有偏差"))

    # 5) 异常断开被隔离
    for cl in clients:
        cl.clear()
    c.sock.close()               # 直接关闭，模拟崩溃
    a.pump(0.6)
    b.pump(0.6)
    la = a.of("userlist")[-1]["users"] if a.of("userlist") else []
    lb = b.of("userlist")[-1]["users"] if b.of("userlist") else []
    check("客户端异常断开后列表收敛且一致",
          la == lb and sorted(la) == ["PyAlice", "PyBob"],
          "剩余在线 = %s；两端一致：%s" % (la, "是" if la == lb else "否"))

    a.close()
    b.close()

    print("=" * 74)
    print("  独立端到端验证汇总：%d / %d 项通过" % (passed, total))
    print("=" * 74)
    return 0 if passed == total else 1


if __name__ == "__main__":
    sys.exit(main())
