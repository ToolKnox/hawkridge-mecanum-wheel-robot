#!/usr/bin/env python3
"""Serve the robot's joystick page on a desktop with a host build of the web API (no board needed).

Usage: python3 firmware/host-tests/serve_page.py [port] [build dir]
Builds host-tests/api_server.cpp with g++ into the build dir (default ./build), then serves http://127.0.0.1:<port>/
(default 8080). The page is taken from mecanum/web_page.h, every /api/... request goes to the same robot logic that
runs on the board. Nothing moves: the "robot" only exists in memory. Copyright (c) 2026 Hawkridge, MIT licence.
"""
import os
import re
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "mecanum")


def build(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    exe = os.path.join(out_dir, "api_server")
    subprocess.run(["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", "-O1", "-I" + SRC, "-o", exe,
                    os.path.join(HERE, "api_server.cpp")], check=True)
    return exe


def page():
    text = open(os.path.join(SRC, "web_page.h"), encoding="utf-8").read()
    return re.search(r'R"HTML\((.*)\)HTML"', text, re.S).group(1).encode("utf-8")


class Api:
    def __init__(self, exe):
        self.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
        self.lock = threading.Lock()

    def call(self, path, query, body):
        line = "%s\t%s\t%s\n" % (path, query, body.replace("\n", " ").replace("\t", " "))
        with self.lock:
            self.p.stdin.write(line)
            self.p.stdin.flush()
            return self.p.stdout.readline().strip()


def make_handler(api, html):
    class H(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def reply(self, code, ctype, data):
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def route(self, method):
            u = urlsplit(self.path)
            n = int(self.headers.get("Content-Length") or 0)
            body = self.rfile.read(n).decode("utf-8", "replace") if n else ""
            if method == "GET" and u.path == "/":
                return self.reply(200, "text/html", html)
            gets = ("/api/status", "/api/drive")
            posts = ("/api/arm", "/api/disarm", "/api/stop", "/api/cmd", "/api/set", "/host/pack")
            if (method == "GET" and u.path in gets) or (method == "POST" and u.path in posts):
                return self.reply(200, "application/json", api.call(u.path, u.query, body).encode())
            return self.reply(404, "text/plain", b"not found")

        def do_GET(self):
            self.route("GET")

        def do_POST(self):
            self.route("POST")

    return H


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8080
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "build")
    api = Api(build(out))
    srv = ThreadingHTTPServer(("127.0.0.1", port), make_handler(api, page()))
    print("page at http://127.0.0.1:%d/ (Ctrl+C to stop)" % port, flush=True)
    try:
        srv.serve_forever()
    finally:
        api.p.kill()


if __name__ == "__main__":
    main()
