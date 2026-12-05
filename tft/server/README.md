# Mosquitto 服务端部署（主机原生，不使用 Docker）

## 1. 需要开放的端口

| 端口 | 协议 | 是否必需 | 用途 |
|---|---|---|---|
| **1883** | TCP | **必需** | ESP32 设备连接 Broker |
| **8084** | TCP | 公网手机控制**必需** | 手机 H5 的 WSS（需证书） |
| 8083 | TCP | 可选 | 明文 WebSocket，仅局域网调试 |
| 8883 | TCP | 可选 | 设备 TLS 加密接入 |
| 443 | TCP | 可选 | 自行托管 H5 页面时 |

- 同局域网调试：放行 **1883 + 8083**，页面用 `ws://服务器IP:8083/mqtt`。
- 跨网络且页面走 HTTPS：放行 **1883 + 8084**，页面用 `wss://域名:8084/mqtt`。
- 8083/8084 是 MQTT over WebSocket 端口，不是 HTTP 端口。
- 云服务器需在**安全组**放行，同时放行系统防火墙（一键部署脚本可加 `--open-firewall`）。

## 2. 一键部署

### Linux（Debian / Ubuntu）

```bash
cd server
chmod +x deploy.sh uninstall.sh
sudo ./deploy.sh
```

自动生成密码并放行本机防火墙：

```bash
sudo APP_PASS='手机端密码' DEV_PASS='设备端密码' ./deploy.sh --open-firewall
```

脚本执行内容：

1. 未安装时自动 `apt-get install mosquitto mosquitto-clients`
2. 创建 /var/lib/mosquitto、/var/log/mosquitto 并设置属主
3. 生成 `config/passwd`（账号 `app` / `esp32`）
4. 复制 `config/mosquitto.conf`、`acl`、`passwd` 到 `/etc/mosquitto/`
5. `systemctl enable --now mosquitto` 并检查启动状态
6. 可选放行 1883 / 8083 / 8084

### Windows

先安装 Mosquitto（勾选安装为服务），然后用管理员 PowerShell：

```powershell
cd server
.\deploy.ps1 -OpenFirewall
```

脚本会把配置复制到安装目录、自动改写 Linux 路径、重启服务并可选放行防火墙端口。

## 3. 一键清除

### Linux

```bash
sudo ./uninstall.sh            # 清除配置与数据，保留软件包
sudo ./uninstall.sh --purge    # 连同 mosquitto 软件包一起卸载
sudo ./uninstall.sh --yes      # 跳过确认，用于自动化
```

清除内容：

| 路径 / 对象 | 说明 |
|---|---|
| `/etc/mosquitto` | 配置、密码、ACL、证书 |
| `/var/lib/mosquitto` | retained 消息与持久化数据 |
| `/var/log/mosquitto` | 日志 |
| `server/config/passwd` | 项目内生成的密码文件 |
| 防火墙规则 | 1883 / 8083 / 8084 |
| systemd 服务 | 停止并禁用 |
| 软件包 | 仅 `--purge` 时卸载 |

### Windows

```powershell
.\uninstall.ps1                # 清除配置与数据，保留软件
.\uninstall.ps1 -Purge         # 同时卸载 Mosquitto
.\uninstall.ps1 -Force         # 跳过确认
```

删除安装目录下的 `mosquitto.conf`、`acl`、`passwd`、`certs`、`data`、`log`，移除防火墙规则与项目内 `config\passwd`，停止并禁用服务。

> 项目中的 `config/mosquitto.conf` 与 `config/acl` 是部署模板，不会删除，便于重新部署；系统上的实际配置与运行数据全部清除。

## 4. 手动部署（不使用脚本时）

```bash
sudo apt install -y mosquitto mosquitto-clients
cd server && ./generate-passwd.sh

sudo cp config/mosquitto.conf /etc/mosquitto/mosquitto.conf
sudo cp config/acl /etc/mosquitto/acl
sudo cp config/passwd /etc/mosquitto/passwd
sudo chown mosquitto:mosquitto /etc/mosquitto/passwd /etc/mosquitto/acl
sudo chmod 640 /etc/mosquitto/passwd
sudo systemctl enable --now mosquitto
```

Windows 手动方式：把三个文件复制到安装目录，将 `mosquitto.conf` 中 `/etc/mosquitto`、`/var/lib/mosquitto` 改成实际路径后重启服务。

## 5. 启用 WSS（公网手机端）

H5 页面若以 HTTPS 打开，必须连接 `wss://域名:8084/mqtt`。

```bash
sudo certbot certonly --standalone -d mqtt.example.com

sudo mkdir -p /etc/mosquitto/certs
sudo cp /etc/letsencrypt/live/mqtt.example.com/fullchain.pem /etc/mosquitto/certs/
sudo cp /etc/letsencrypt/live/mqtt.example.com/privkey.pem /etc/mosquitto/certs/
sudo chown -R mosquitto:mosquitto /etc/mosquitto/certs
sudo chmod 640 /etc/mosquitto/certs/privkey.pem
```

取消 `/etc/mosquitto/mosquitto.conf` 中 8084 段注释，`sudo systemctl restart mosquitto`。证书续期后重新复制并重启。

## 6. 验证

```bash
sudo systemctl status mosquitto
ss -lntp | grep -E ':(1883|8083|8084)'

mosquitto_sub -h 127.0.0.1 -p 1883 -u app -P '<password>' -t 'tft/#' -v

mosquitto_pub -h 127.0.0.1 -p 1883 -u app -P '<password>' \
  -t 'tft/ESP32-A1B2C3/cmd' -q 1 -m '{"action":"cyan","seq":1}'
```

## 7. 权限模型

- `app`：读所有设备状态，写所有设备指令
- `esp32`：读所有指令，写所有状态
- 设备只订阅自身主题，配合 ACL 实现按设备隔离

如需账号级强隔离，在 `acl` 中为每台设备建独立账号（用户名即设备编号）：

```text
user ESP32-A1B2C3
topic read tft/ESP32-A1B2C3/cmd
topic write tft/ESP32-A1B2C3/state
```

此时 `config.h` 中的 `MQTT_USER` / `MQTT_PASS` 按设备填写。

## 8. 常见问题

**启动失败，提示 Address already in use**
`ss -lntp | grep 1883`（Windows：`netstat -ano | findstr 1883`）查找并结束占用进程。

**无法读取 passwd / 权限不足**
`sudo chown mosquitto:mosquitto /etc/mosquitto/passwd`，权限 640。

**手机能连 8083 却连不上 8084**
多为证书路径错误、私钥权限过宽，或安全组未放行 8084。查看 `journalctl -u mosquitto -n 50`。

**设备连不上但密码正确**
确认 ACL 允许 `esp32` 读写 `tft/#`，并检查是否只放行了 8083 而漏了 1883。

**清除后端口仍被占用**
`uninstall.sh` 会提示占用进程；确认没有其他 Mosquitto 实例或手动启动的进程。
