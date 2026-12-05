#!/usr/bin/env bash
# 把 Let's Encrypt 证书同步给 Mosquitto，并重启相关服务
# 放到 /etc/letsencrypt/renewal-hooks/deploy/lamp.sh，续期后会自动执行
set -euo pipefail

DOMAIN="${LAMP_DOMAIN:-$(ls /etc/letsencrypt/live | grep -v README | head -n 1)}"
SRC="/etc/letsencrypt/live/${DOMAIN}"
DST="/etc/mosquitto/certs"

install -d -o mosquitto -g mosquitto -m 750 "$DST"
install -o mosquitto -g mosquitto -m 640 "$SRC/fullchain.pem" "$DST/server.crt"
install -o mosquitto -g mosquitto -m 640 "$SRC/privkey.pem" "$DST/server.key"

systemctl restart mosquitto
systemctl try-restart lamp-http.service || true
