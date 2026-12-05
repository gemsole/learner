# ESP32-S3 MQTT 远程灯控 + 动态 WiFi 切换

ESP32-S3 + ST7735 1.8" TFT + WS2812，配合公网 Mosquitto 实现：设备永久唯一编号、免改代码换 WiFi、手机跨网精准控灯、四类计数本地持久化、屏幕统计与 WiFi 名称实时显示。

## 1. 目录结构

```text
tft/
├─ firmware/                 PlatformIO 工程（Arduino 框架）
│  ├─ platformio.ini
│  ├─ libs/                  离线依赖库（Adafruit GFX/ST7735/NeoPixel、PubSubClient）
│  ├─ include/config.h       引脚、Broker、账号等全部配置
│  ├─ src/
│  │  ├─ main.cpp            主流程与按键
│  │  ├─ storage.*           NVS：设备编号 / WiFi / 计数
│  │  ├─ led_ctrl.*          WS2812
│  │  ├─ display.*           ST7735 界面
│  │  ├─ wifi_mgr.*          STA 连接 + AP 网页配网
│  │  ├─ mqtt_mgr.*          MQTT 连接、订阅、状态上报
│  │  ├─ cn_font.h           自动生成的中文点阵
│  │  └─ ...
│  └─ tools/gen_font.py      重新生成中文点阵（可选）
├─ web/index.html            手机 H5 控制台（单文件）
├─ web/mqtt.min.js           MQTT 客户端（本地引入，不依赖 CDN）
├─ server/                   Mosquitto 配置与部署脚本
└─ docs/protocol.md          MQTT 主题协议
```

## 2. 硬件接线

| ST7735 引脚 | ESP32-S3 | 说明 |
|---|---|---|
| VCC | 3.3V | 禁止接 5V |
| GND | GND | — |
| NC | 悬空 | 模块无 MISO |
| CLK | GPIO12 | SPI SCK |
| SDA | GPIO11 | SPI MOSI |
| RS | GPIO9 | DC |
| RST | GPIO8 | 复位 |
| CS | GPIO10 | 片选 |

- WS2812 数据脚：GPIO48（板载 RGB 直接可用；外接灯带改 `config.h` 的 `PIN_LED` 与 `LED_COUNT`）
- 配网按键：板载 BOOT（GPIO0），长按 5 秒清除 WiFi 并进入配网
- 屏幕无背光控制脚，上电常亮
- 若画面整体偏移几个像素，调整 `config.h` 中 `TFT_COL_OFFSET` / `TFT_ROW_OFFSET`（常见 0/0、0/1、2/1）

## 3. 快速开始

### 3.1 部署服务器（主机原生 Mosquitto，不用 Docker）

```bash
cd server
chmod +x deploy.sh uninstall.sh
sudo ./deploy.sh                 # 一键安装、配置账号、启动服务
# sudo APP_PASS='xxx' DEV_PASS='yyy' ./deploy.sh --open-firewall
```

清除（删除全部配置与运行数据，不留残留）：

```bash
sudo ./uninstall.sh              # 保留软件包
sudo ./uninstall.sh --purge      # 连同 Mosquitto 一起卸载
```

需要开放的端口：

| 端口 | 必需性 | 用途 |
|---|---|---|
| 1883/TCP | 必需 | ESP32 连接 Broker |
| 8084/TCP | 公网手机端必需 | H5 的 WSS |
| 8083/TCP | 可选 | 局域网明文 WebSocket 调试 |
| 8883/TCP | 可选 | 设备 TLS |

公网 H5 需要 WSS（8084）：申请证书后取消 `/etc/mosquitto/mosquitto.conf` 中 8084 段注释并重启服务。详细步骤见 [server/README.md](server/README.md)。

### 3.2 配置固件

编辑 `firmware/include/config.h`：

```cpp
#define MQTT_HOST "你的服务器域名或 IP"
#define MQTT_PORT 1883
#define MQTT_USER "esp32"
#define MQTT_PASS "设备账号密码"
```

### 3.3 编译烧录

```bash
cd firmware
pio run                  # 编译
pio run -t upload        # 烧录（USB 连接 ESP32-S3）
pio device monitor       # 查看串口日志
```

首次编译使用本机已安装的 `espressif32@6.9.0` 平台与 `libs/` 下的离线依赖，无需联网；如需升级依赖库，可把 `lib_deps` 改回仓库版本号。

### 3.4 配网

1. 首次上电无 WiFi 记录，屏幕底部显示 `AP:ESP32-XXXXXX_Setup`，设备开启同名热点。
2. 手机连接该热点，浏览器打开 `http://192.168.4.1`（部分手机会自动跳转）。
3. 选择或输入 WiFi 名称与密码，保存后设备自动重启并连接。
4. 连接成功后屏幕底部显示当前 WiFi 名称，顶部圆点变绿表示 MQTT 已连上。

更换网络：任意时刻长按 BOOT 5 秒 → 重新进入配网。

### 3.5 手机控制

1. 打开 `web/index.html`（公网部署到任意静态服务器，或本地用 HTTPS 环境打开）。
2. 修改文件顶部 `CONFIG`：`brokerUrl`、`username`（app）、`password`。
3. 输入屏幕顶部显示的设备编号，点击四个按键即可控灯。
4. 页面会回读设备在线状态、当前颜色、四项计数、WiFi 与信号强度。

> 页面通过 WSS 连接 8084。局域网调试可临时改为 `ws://服务器IP:8083/mqtt`，但 HTTPS 页面不能混合加载明文 WebSocket。

## 4. 功能说明

### 设备唯一编号

芯片出厂 MAC 生成 `ESP32-XXXXXX`，首启写入 NVS 的 `dev` 命名空间，重启、换网、重新烧录（不擦除 NVS）都不变，无需逐台改代码。

### 数据持久化

| 命名空间 | 内容 | 写入时机 |
|---|---|---|
| `dev` | 设备编号 | 仅首次上电 |
| `wifi` | SSID / 密码 | 配网保存时 |
| `stats` | 四类累计次数 | 每次动作后立即写入 |

### 自动重连

- WiFi 断开每 10 秒自动重连，不清除编号与计数
- MQTT 掉线每 5 秒重连，连上后自动重新订阅并上报状态
- 服务器通过遗嘱消息把离线状态推给手机端

### 屏幕布局

- 顶部：设备编号 + MQTT 在线圆点
- 中部：2×2 统计（青色 / 绿色 / 蓝色 / 熄灭），数值变化局部刷新，不闪屏
- 底部：当前 WiFi 名称（过长自动截断）

## 5. 验收对照

| 要求 | 实现位置 |
|---|---|
| 设备唯一固定编号 | `storage.cpp`（MAC → NVS） |
| 主题绑定设备 ID、不串控 | `mqtt_mgr.cpp` + `server/config/acl` |
| 计数重启/换网不丢 | `storage.cpp` NVS `stats` |
| 四种远程动作 | `main.cpp` / `led_ctrl.cpp` |
| TFT 四项统计 + WiFi | `display.cpp` |
| 免改代码切换 WiFi | `wifi_mgr.cpp` AP 网页配网 |
| 上电自动连 MQTT、断线重连 | `mqtt_mgr.cpp` |
| 手机端四键控制与回读 | `web/index.html` |
| 多设备隔离 | 每设备独立主题 + ACL |
| 服务器配置与说明 | `server/` |

## 6. 常见问题

**屏幕白屏或花屏**
- 检查 3.3V 供电与地线；确认 `INITR_BLACKTAB` 驱动与屏幕批次匹配。
- 调整 `TFT_COL_OFFSET` / `TFT_ROW_OFFSET` 解决偏移。

**灯不亮**
- 确认 WS2812 数据脚与 `PIN_LED` 一致；外接灯带需共地并单独供电。
- 板载 RGB 的引脚因板型而异，可查开发板丝印。

**MQTT 连不上**
- 串口日志会打印 `state=` 错误码：`-2` 网络失败、`4` 账号密码错误、`5` 未授权。
- 检查服务器防火墙是否放行 1883，`allow_anonymous false` 是否生效。

**手机页面连不上**
- 公网 HTTPS 页面必须用 `wss://...:8084/mqtt`，且 8084 证书配置正确。
- 局域网明文调试用 `ws://...:8083/mqtt`，页面需以 http 打开。

**计数清零**
- 仅长按配网不会清零；执行 `pio run -t erase` 或擦除 NVS 才会清除。
