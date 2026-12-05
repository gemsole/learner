# MQTT 通信协议

## 1. 设备编号

- 格式：`ESP32-XXXXXX`（6 位大写十六进制）
- 来源：芯片出厂 MAC 低 24 位，首次上电写入 NVS，此后永久不变
- 用途：MQTT 主题、TFT 顶部显示、H5 目标设备输入

## 2. 主题

| 用途 | 主题 | 发布方 | QoS | Retain |
|---|---|---|---|---|
| 控制指令 | `tft/{deviceId}/cmd` | 手机 / 调试工具 | 1 | 否 |
| 状态回读 | `tft/{deviceId}/state` | 设备 | 1 | 是 |
| 遗嘱消息 | `tft/{deviceId}/state` | Broker（设备掉线时） | 1 | 是 |

- 设备只订阅自己的 `tft/{deviceId}/cmd`，不订阅通配符，从协议层避免串控。
- 状态主题为 retained，手机端订阅后立即收到最近一次状态。

## 3. 控制指令

标准 JSON：

```json
{"action": "cyan", "seq": 1024}
```

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `action` | string | 是 | `off` / `cyan` / `green` / `blue` / `status` |
| `seq` | number | 否 | 请求序号，设备在状态回执中原样带回，用于确认执行 |

- `off` 熄灭并累加“熄灭”计数
- `cyan` 青色并累加“青色”计数
- `green` 绿色并累加“绿色”计数
- `blue` 蓝色并累加“蓝色”计数
- `status` 仅请求一次状态回读，不改灯、不计数

兼容纯文本负载，便于 MQTTX 调试：直接发送 `cyan`、`green`、`blue`、`off`。

## 4. 状态回读

```json
{
  "id": "ESP32-A1B2C3",
  "online": true,
  "action": "cyan",
  "seq": 1024,
  "counts": {"cyan": 128, "green": 64, "blue": 37, "off": 205},
  "wifi": "MyHome_5G",
  "rssi": -58,
  "ip": "192.168.1.23",
  "ts": 1733300000
}
```

| 字段 | 说明 |
|---|---|
| `id` | 设备编号 |
| `online` | 在线状态，掉线时由遗嘱消息置为 `false` |
| `action` | 最近一次执行的动作 |
| `seq` | 对应指令的 `seq`；心跳与主动上报为 0 |
| `counts` | 四类动作的累计次数（NVS 持久化） |
| `wifi` | 当前连接（或配网热点）名称 |
| `rssi` | 信号强度 dBm |
| `ip` | 设备局域网 IP |
| `ts` | NTP 时间戳；未同步成功时为 0 |

发布时机：连接成功、每次动作执行后、每 30 秒心跳。

遗嘱消息：

```json
{"id": "ESP32-A1B2C3", "online": false}
```

## 5. 交互时序

```text
手机                        Broker                        设备
 |--- SUB tft/ESP32-A1B2C3/state -->|                          |
 |<-- retained state ---------------|                          |
 |--- PUB cmd {action:cyan,seq:1} -->|--- cmd ----------------->|
 |                                  |         执行 + 计数入库   |
 |<-- PUB state {seq:1} -------------|<-- state（retained）------|
```

## 6. 调试命令

```bash
# 订阅状态
mosquitto_sub -h <broker> -p 1883 -u app -P <password> -t 'tft/ESP32-A1B2C3/state' -v

# 发送青色指令
mosquitto_pub -h <broker> -p 1883 -u app -P <password> \
  -t 'tft/ESP32-A1B2C3/cmd' -q 1 -m '{"action":"cyan","seq":1}'

# 纯文本调试
mosquitto_pub -h <broker> -p 1883 -u app -P <password> \
  -t 'tft/ESP32-A1B2C3/cmd' -m off
```

## 7. 账号与权限

| 账号 | 权限 |
|---|---|
| `app` | 读 `tft/+/state`，写 `tft/+/cmd` |
| `esp32` | 读 `tft/+/cmd`，写 `tft/+/state` |

端口：`1883` 设备 TCP、`8083` 明文 WebSocket（调试）、`8084` WSS（公网 H5）、`8883` 设备 TLS（可选）。

## 8. 手机端接入示例

```js
const client = mqtt.connect('wss://<domain>:8084/mqtt', {
  username: 'app',
  password: '<password>'
});

client.on('connect', () => {
  client.subscribe('tft/ESP32-A1B2C3/state', { qos: 1 });
});

client.publish('tft/ESP32-A1B2C3/cmd', JSON.stringify({ action: 'cyan', seq: 1 }), { qos: 1 });
```
