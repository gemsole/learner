# ESP32-S3 青灯控制器 · 部署说明

远程控制链路：

```
手机浏览器 ── https://域名 ──> Python 静态页面（443）
     │
     └─ wss://域名:9002 ──> Mosquitto（TLS WebSocket）
                                  ▲
                                  │ 8883（MQTT over TLS）
                             ESP32-S3
```

全部使用系统原生软件：Mosquitto + certbot + Python3，不使用 Docker、不使用 Nginx。

---

## 0. 需要准备

- 一台有公网 IP 的 VPS（Ubuntu 22.04 / 24.04，香港或海外，免备案）
- 一个域名，添加 A 记录指向 VPS 公网 IP（没有域名可用 DuckDNS 免费二级域名）
- 云厂商安全组放行：22、80、443、8883

---

## 1. 安装软件

```bash
sudo apt update
sudo apt install -y mosquitto mosquitto-clients certbot python3
```

## 2. 申请 HTTPS 证书

先确认 80 端口没有被占用（certbot 临时使用），然后：

```bash
sudo certbot certonly --standalone -d lamp.example.com \
  --agree-tos -m you@example.com --no-eff-email
```

把 `lamp.example.com` 换成你的域名、邮箱换成你的邮箱。成功后证书在
`/etc/letsencrypt/live/lamp.example.com/`。

## 3. 创建 MQTT 账号

```bash
sudo mosquitto_passwd -c /etc/mosquitto/passwd lamp
sudo chown mosquitto:mosquitto /etc/mosquitto/passwd
sudo chmod 600 /etc/mosquitto/passwd
```

按提示输入密码，这个密码后面要同时填进 `include/config.h` 和网页里。

## 4. 部署 Mosquitto 配置

```bash
sudo cp server/mosquitto/lamp.conf /etc/mosquitto/conf.d/lamp.conf
sudo cp server/deploy-cert.sh /etc/letsencrypt/renewal-hooks/deploy/lamp.sh
sudo chmod +x /etc/letsencrypt/renewal-hooks/deploy/lamp.sh
sudo /etc/letsencrypt/renewal-hooks/deploy/lamp.sh
sudo systemctl enable --now mosquitto
sudo systemctl status mosquitto --no-pager
```

`deploy-cert.sh` 会把证书复制到 `/etc/mosquitto/certs/` 并设置好权限，之后每次
certbot 续期都会自动执行。

## 5. 部署网页服务

```bash
sudo mkdir -p /opt/lamp-web
sudo cp -r server/html /opt/lamp-web/
sudo cp server/lamp_http.py /opt/lamp-web/
sudo cp server/systemd/lamp-http.service /etc/systemd/system/
sudo sed -i 's/lamp.example.com/你的域名/' /etc/systemd/system/lamp-http.service
sudo systemctl daemon-reload
sudo systemctl enable --now lamp-http
```

## 6. 防火墙

```bash
sudo ufw allow 22/tcp
sudo ufw allow 80/tcp
sudo ufw allow 443/tcp
sudo ufw allow 8883/tcp
sudo ufw enable
```

## 7. 验证服务端

终端 A 订阅（把域名、密码替换成你的）：

```bash
mosquitto_sub -h lamp.example.com -p 8883 \
  --cafile /etc/ssl/certs/ca-certificates.crt \
  -u lamp -P '你的MQTT密码' -t 'lamp/lamp-01/#' -v
```

终端 B 发指令：

```bash
mosquitto_pub -h lamp.example.com -p 8883 \
  --cafile /etc/ssl/certs/ca-certificates.crt \
  -u lamp -P '你的MQTT密码' -t 'lamp/lamp-01/cmd' -m toggle
```

浏览器打开 `https://你的域名`，应看到单按钮页面。

## 8. 配置并烧录 ESP32

1. 修改 [include/config.h](../include/config.h)：
   - `MQTT_HOST`：你的域名
   - `MQTT_USER` / `MQTT_PASS`：第 3 步创建的账号
   - `LED_PIN`：DevKitC-1 填 `38`，SuperMini 填 `48`，Zero 填 `21`
2. 修改 `server/html/index.html` 顶部的 `BROKER` / `USER` / `PASS` / `DEVICE`，与上面一致，然后重新执行第 5 步的 `sudo cp -r server/html /opt/lamp-web/` 覆盖。
3. 烧录：

```bash
pio run -t upload
pio device monitor
```

## 9. 首次配网

1. 上电后，手机搜索 WiFi 热点 `Lamp-Setup`，密码 `lamp1234`
2. 连接后会自动弹出配网页面（没弹出就浏览器打开 `192.168.4.1`）
3. 选择家里的 WiFi 并输入密码，保存后设备自动联网
4. TFT 显示 `OFF`、WiFi 名称、次数统计；手机打开 `https://你的域名` 即可控制

## 10. 更换 WiFi

- 设备连不上已保存的 WiFi 时，重启后会自动回到 `Lamp-Setup` 配网热点
- 也可以远程发指令清空配置：

```bash
mosquitto_pub -h 你的域名 -p 8883 --cafile /etc/ssl/certs/ca-certificates.crt \
  -u lamp -P '你的MQTT密码' -t 'lamp/lamp-01/cmd' -m wifi_reset
```

设备重启后进入配网流程，重新选 WiFi 即可，不需要重新烧录。

## 11. 证书续期

```bash
sudo certbot renew --dry-run
systemctl list-timers | grep certbot
```

如果系统没有 certbot 定时器，添加 cron：

```bash
echo '0 3 * * * root certbot renew --quiet' | sudo tee /etc/cron.d/certbot-renew
```

---

## 硬件接线

| TFT ST7735 引脚 | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| NC | 悬空（背光常亮） |
| CLK | GPIO18 |
| SDA | GPIO23 |
| RS (DC) | GPIO2 |
| RST | GPIO4 |
| CS | GPIO5 |

WS2812 使用板载灯珠，默认 GPIO48，只改 `LED_PIN` 一个常量即可适配。

---

## 常见问题

| 现象 | 处理 |
|---|---|
| TFT 花屏 / 画面偏移 | 把 `platformio.ini` 里的 `-DST7735_INITB=1` 换成 `-DST7735_GREENTAB=1` 或 `-DST7735_REDTAB=1` 重试 |
| 颜色红蓝颠倒 | 改 `-DTFT_RGB_ORDER=TFT_RGB` 为 `-DTFT_RGB_ORDER=TFT_BGR` |
| 板载灯不亮 | 改 `include/config.h` 的 `LED_PIN`（38 / 48 / 21） |
| 网页一直显示“连接中” | 把 `index.html` 里 BROKER 的 `/mqtt` 改成 `/` 再试；检查 9002 端口和账号密码 |
| ESP32 连不上 MQTT | 检查安全组和 ufw 是否放行 8883；`mosquitto_passwd` 文件权限是否为 600 且属主为 mosquitto |
| 网页打不开 | 检查 443、证书域名是否一致；`journalctl -u lamp-http -n 50` 看报错 |

## 安全提示

- 网页源码中包含 MQTT 账号密码，任何拿到该网页的人都能控灯，请使用独立强密码
- 如需进一步限制，可启用 Mosquitto 的 ACL：创建 `/etc/mosquitto/acl`：

```
user lamp
topic readwrite lamp/#
```

  并在 `/etc/mosquitto/conf.d/lamp.conf` 末尾加 `acl_file /etc/mosquitto/acl`，然后重启 mosquitto。
- ESP32 固件为简化配置使用了 `setInsecure()` 跳过证书校验；对家庭灯控足够，如需要更严格可改为 `setCACert()` 固定根证书。
