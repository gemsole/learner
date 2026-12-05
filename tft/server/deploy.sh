#!/usr/bin/env bash
# 一键部署主机原生 Mosquitto（Debian / Ubuntu）
# 用法：sudo ./deploy.sh [--open-firewall]
# 密码来源优先级：环境变量 APP_PASS / DEV_PASS > 已有 config/passwd > 交互输入
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC_DIR="$SCRIPT_DIR/config"
ETC_DIR="/etc/mosquitto"
DATA_DIR="/var/lib/mosquitto"
LOG_DIR="/var/log/mosquitto"
OPEN_FW=0

usage() {
  cat <<'EOF'
用法: sudo ./deploy.sh [--open-firewall]

  --open-firewall  部署后用 ufw / firewalld 放行 1883、8083、8084
  -h, --help       查看帮助

环境变量:
  APP_PASS  手机端账号 app 的密码
  DEV_PASS  设备端账号 esp32 的密码
  两者都提供时自动生成密码文件；否则复用 config/passwd 或交互输入。
EOF
}

for arg in "$@"; do
  case "$arg" in
    --open-firewall) OPEN_FW=1 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "未知参数: $arg"; usage; exit 1 ;;
  esac
done

if [ "$(id -u)" -ne 0 ]; then
  echo "请使用 sudo 运行：sudo ./deploy.sh"
  exit 1
fi

if ! command -v apt-get >/dev/null 2>&1; then
  echo "当前脚本仅支持 Debian / Ubuntu（未找到 apt-get）"
  exit 1
fi

for f in mosquitto.conf acl; do
  if [ ! -f "$SRC_DIR/$f" ]; then
    echo "缺少配置文件: $SRC_DIR/$f"
    exit 1
  fi
done

if ! command -v mosquitto >/dev/null 2>&1; then
  echo "==> 安装 Mosquitto"
  apt-get update
  DEBIAN_FRONTEND=noninteractive apt-get install -y mosquitto mosquitto-clients
fi

echo "==> 准备目录"
install -d -o mosquitto -g mosquitto "$DATA_DIR"
install -d -o mosquitto -g mosquitto "$LOG_DIR"
mkdir -p "$ETC_DIR"

if [ -n "${APP_PASS:-}" ] && [ -n "${DEV_PASS:-}" ]; then
  echo "==> 使用环境变量生成密码文件"
  rm -f "$SRC_DIR/passwd"
  mosquitto_passwd -c -b "$SRC_DIR/passwd" app "$APP_PASS"
  mosquitto_passwd -b "$SRC_DIR/passwd" esp32 "$DEV_PASS"
elif [ -f "$SRC_DIR/passwd" ]; then
  echo "==> 复用已有 $SRC_DIR/passwd"
else
  echo "==> 生成账号密码"
  read -r -s -p "手机端账号 app 的密码: " APP_PASS; echo
  read -r -s -p "设备端账号 esp32 的密码: " DEV_PASS; echo
  rm -f "$SRC_DIR/passwd"
  mosquitto_passwd -c -b "$SRC_DIR/passwd" app "$APP_PASS"
  mosquitto_passwd -b "$SRC_DIR/passwd" esp32 "$DEV_PASS"
fi

echo "==> 安装配置到 $ETC_DIR"
install -m 644 "$SRC_DIR/mosquitto.conf" "$ETC_DIR/mosquitto.conf"
install -m 640 "$SRC_DIR/acl" "$ETC_DIR/acl"
install -m 640 "$SRC_DIR/passwd" "$ETC_DIR/passwd"
chown mosquitto:mosquitto "$ETC_DIR/acl" "$ETC_DIR/passwd"

echo "==> 启动服务"
systemctl enable mosquitto >/dev/null 2>&1 || true
systemctl restart mosquitto
sleep 1
if ! systemctl is-active --quiet mosquitto; then
  echo "Mosquitto 启动失败，请查看：journalctl -u mosquitto -n 50"
  exit 1
fi

if [ "$OPEN_FW" -eq 1 ]; then
  echo "==> 放行防火墙端口"
  if command -v ufw >/dev/null 2>&1 && ufw status 2>/dev/null | grep -q "Status: active"; then
    ufw allow 1883/tcp
    ufw allow 8083/tcp
    ufw allow 8084/tcp
  elif command -v firewall-cmd >/dev/null 2>&1 && systemctl is-active --quiet firewalld; then
    firewall-cmd --permanent --add-port=1883/tcp
    firewall-cmd --permanent --add-port=8083/tcp
    firewall-cmd --permanent --add-port=8084/tcp
    firewall-cmd --reload
  else
    echo "未检测到已启用的 ufw / firewalld，请手动放行端口"
  fi
fi

echo
echo "部署完成"
echo "  账号：app（手机端） / esp32（设备端）"
echo "  配置：$ETC_DIR/mosquitto.conf"
echo "  数据：$DATA_DIR"
echo "  端口：1883 设备 MQTT，8083 WebSocket 调试，8084 WSS（需证书）"
echo
echo "云服务器还需在安全组放行 1883、8084。"
echo "自检命令："
echo "  mosquitto_sub -h 127.0.0.1 -u app -P '<密码>' -t 'tft/#' -v"
