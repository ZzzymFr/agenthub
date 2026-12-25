"""仅在回环地址运行，不读取任何真实账户凭证。"""
import base64
import hashlib
import os
import struct
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def reply(self, status, data=b"", mime="text/plain"):
        self.send_response(status)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Content-Type", mime)
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        if self.path == "/echo" and self.headers.get("X-Test") == "first":
            self.reply(200, body)
        elif self.path == "/events" and self.headers["Accept"] == "text/event-stream":
            # 超过一次 curl 写回调的容量，涵盖长注释、混合换行和未结束的最后一条记录。
            data = (b"\xef\xbb\xbfid: 9\r\n:" + b"x" * 20000 +
                    b"\revent: delta\ndata: abc\r\ndata:123\r\n\r\ndata:\n\ndata: incomplete")
            self.reply(200, data, "text/event-stream; charset=utf-8")
        else:
            self.reply(403, b"denied")

    def do_GET(self):
        if self.path == "/clean" and "X-Test" not in self.headers:
            self.reply(204)
        elif self.path in ("/socket", "/idle") and self.headers.get("X-Test") == "websocket":
            self.websocket()
        else:
            self.reply(403)

    def websocket(self):
        self.close_connection = True
        key = self.headers["Sec-WebSocket-Key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
        self.send_response(101)
        self.send_header("Upgrade", "websocket")
        self.send_header("Connection", "Upgrade")
        self.send_header("Sec-WebSocket-Accept", base64.b64encode(hashlib.sha1(key.encode()).digest()).decode())
        self.end_headers()
        if self.path == "/idle":
            self.rfile.read(1)
            return
        for _ in range(2):
            opcode, length = self.rfile.read(2)
            assert opcode == 0x81 and length & 128
            length &= 127
            if length == 126:
                length = struct.unpack("!H", self.rfile.read(2))[0]
            elif length == 127:
                length = struct.unpack("!Q", self.rfile.read(8))[0]
            mask = self.rfile.read(4)
            data = bytes(value ^ mask[i % 4] for i, value in enumerate(self.rfile.read(length)))
            # 分片文本，中间插入一个 pong，后半段还要经过多次 curl_ws_recv。
            self.wfile.write(b"\x01\x01" + data[:1] + b"\x8a\x00")
            rest = data[1:]
            size = bytes([len(rest)]) if len(rest) < 126 else b"\x7f" + struct.pack("!Q", len(rest))
            self.wfile.write(b"\x80" + size + rest)
        self.wfile.write(b"\x88\x02\x03\xe8")
        self.rfile.read(2)


with ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    os.environ["no_proxy"] = "127.0.0.1"
    sys.exit(subprocess.call([sys.argv[1], "127.0.0.1:%d" % server.server_port]))
