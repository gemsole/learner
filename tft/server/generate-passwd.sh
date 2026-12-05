#!/usr/bin/env bash
# 用主机上的 mosquitto_passwd 生成密码文件（不使用 Docker）
# 生成到 server/config/passwd，随后复制到 /etc/mosquitto/passwd
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p config

if ! command -v mosquitto_passwd >/dev/null 2>&1; then
  echo "未找到 mosquitto_passwd，请先安装：sudo apt install mosquitto"
  exit 1
fi

rm -f config/passwd

read -r -s -p "请输入手机端账号 [app] 的密码: " APP_PASS; echo
read -r -s -p "请输入设备端账号 [esp32] 的密码: " DEV_PASS; echo

mosquitto_passwd -c -b config/passwd app "$APP_PASS"
mosquitto_passwd -b config/passwd esp32 "$DEV_PASS"
chmod 640 config/passwd

echo
echo "已生成 config/passwd（账号：app / esp32）"
echo "部署到系统："
echo "  sudo cp config/passwd config/acl config/mosquitto.conf /etc/mosquitto/"
echo "  sudo chown mosquitto:mosquitto /etc/mosquitto/passwd"
echo "  sudo systemctl restart mosquitto"
