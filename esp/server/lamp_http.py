#!/usr/bin/env python3
"""极简 HTTPS 静态页面服务：只托管 html 目录，不包含任何反向代理功能。

环境变量：
  LAMP_DOMAIN   证书域名，默认 lamp.example.com
  LAMP_CERT_DIR 证书目录，默认 /etc/letsencrypt/live/<LAMP_DOMAIN>
  LAMP_WEB_ROOT 页面目录，默认脚本同级的 html/
  LAMP_PORT     监听端口，默认 443
"""

import http.server
import os
import ssl

DOMAIN = os.environ.get("LAMP_DOMAIN", "lamp.example.com")
CERT_DIR = os.environ.get("LAMP_CERT_DIR", f"/etc/letsencrypt/live/{DOMAIN}")
WEB_ROOT = os.environ.get(
    "LAMP_WEB_ROOT",
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "html"),
)
PORT = int(os.environ.get("LAMP_PORT", "443"))


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=WEB_ROOT, **kwargs)

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()


def main():
    httpd = http.server.ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(
        os.path.join(CERT_DIR, "fullchain.pem"),
        os.path.join(CERT_DIR, "privkey.pem"),
    )
    httpd.socket = ctx.wrap_socket(httpd.socket, server_side=True)
    print(f"serving {WEB_ROOT} on https://0.0.0.0:{PORT}", flush=True)
    httpd.serve_forever()


if __name__ == "__main__":
    main()
