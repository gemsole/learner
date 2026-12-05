#!/usr/bin/env bash
# 一键清除主机上的 Mosquitto 配置与数据（默认保留软件包）
# 用法：sudo ./uninstall.sh [--purge] [--yes]
#   --purge  同时卸载 mosquitto / mosquitto-clients 软件包及系统用户
#   --yes    跳过确认（自动化场景）
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ETC_DIR="/etc/mosquitto"
DATA_DIR="/var/lib/mosquitto"
LOG_DIR="/var/log/mosquitto"
PURGE=0
ASSUME_YES=0

usage() {
  cat <<'EOF'
用法: sudo ./uninstall.sh [--purge] [--yes]

删除内容：
  /etc/mosquitto          配置、密码、证书
  /var/lib/mosquitto      retained 消息与持久化数据
  /var/log/mosquitto      日志
  config/passwd           项目内生成的密码文件

  --purge  卸载 mosquitto、mosquitto-clients 软件包
  --yes    跳过交互确认
EOF
}

for arg in "$@"; do
  case "$arg" in
    --purge) PURGE=1 ;;
    --yes) ASSUME_YES=1 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "未知参数: $arg"; usage; exit 1 ;;
  esac
done

if [ "$(id -u)" -ne 0 ]; then
  echo "请使用 sudo 运行：sudo ./uninstall.sh"
  exit 1
fi

echo "即将清除以下内容："
echo "  - 停止并禁用 mosquitto 服务"
echo "  - $ETC_DIR（配置、密码、证书）"
echo "  - $DATA_DIR（持久化数据）"
echo "  - $LOG_DIR（日志）"
echo "  - $SCRIPT_DIR/config/passwd（项目内密码文件）"
echo "  - 之前放行的 1883 / 8083 / 8084 防火墙规则"
if [ "$PURGE" -eq 1 ]; then
  echo "  - mosquitto、mosquitto-clients 软件包"
fi

if [ "$ASSUME_YES" -ne 1 ]; then
  read -r -p "确认清除请输入 yes: " answer
  if [ "$answer" != "yes" ]; then
    echo "已取消"
    exit 1
  fi
fi

echo "==> 停止服务"
systemctl stop mosquitto 2>/dev/null || true
systemctl disable mosquitto 2>/dev/null || true

echo "==> 删除配置与数据"
rm -rf "$ETC_DIR" "$DATA_DIR" "$LOG_DIR"
rm -f "$SCRIPT_DIR/config/passwd"

echo "==> 清理防火墙规则"
if command -v ufw >/dev/null 2>&1; then
  ufw delete allow 1883/tcp >/dev/null 2>&1 || true
  ufw delete allow 8083/tcp >/dev/null 2>&1 || true
  ufw delete allow 8084/tcp >/dev/null 2>&1 || true
fi
if command -v firewall-cmd >/dev/null 2>&1 && systemctl is-active --quiet firewalld; then
  firewall-cmd --permanent --remove-port=1883/tcp >/dev/null 2>&1 || true
  firewall-cmd --permanent --remove-port=8083/tcp >/dev/null 2>&1 || true
  firewall-cmd --permanent --remove-port=8084/tcp >/dev/null 2>&1 || true
  firewall-cmd --reload >/dev/null 2>&1 || true
fi

if [ "$PURGE" -eq 1 ]; then
  echo "==> 卸载软件包"
  if command -v apt-get >/dev/null 2>&1; then
    DEBIAN_FRONTEND=noninteractive apt-get purge -y mosquitto mosquitto-clients || true
    DEBIAN_FRONTEND=noninteractive apt-get autoremove -y || true
  else
    echo "未找到 apt-get，请手动卸载 Mosquitto"
  fi
  rm -rf "$ETC_DIR" "$DATA_DIR" "$LOG_DIR"
fi

if command -v ss >/dev/null 2>&1; then
  if ss -lnt 2>/dev/null | grep -qE ':(1883|8083|8084|8883)\b'; then
    echo "注意：以下端口仍被占用，请检查是否有其他进程："
    ss -lntp 2>/dev/null | grep -E ':(1883|8083|8084|8883)\b' || true
  fi
fi

echo "清除完成，服务、配置与数据均已删除。"
