#pragma once

// ==================== 板载 WS2812 ====================
// 不同 S3 板子的板载灯引脚不同，按你的板子改这一个数字：
//   ESP32-S3-DevKitC-1 -> 38
//   ESP32-S3 SuperMini -> 48
//   ESP32-S3-Zero      -> 21
#define LED_PIN 48
#define LED_COUNT 1
#define LED_BRIGHTNESS 120  // 0-255

// ==================== 配网热点 ====================
// 连不上已保存的 WiFi 时，ESP32 会开启这个热点供手机配网
#define AP_SSID "Lamp-Setup"
#define AP_PASS "lamp1234"  // 至少 8 位

// ==================== MQTT 服务器 ====================
#define MQTT_HOST "lamp.example.com"  // 改成你的域名
#define MQTT_PORT 8883
#define MQTT_USER "lamp"
#define MQTT_PASS "change-me"  // 改成服务器上设置的 MQTT 密码

#define DEVICE_ID "lamp-01"
#define TOPIC_CMD "lamp/" DEVICE_ID "/cmd"
#define TOPIC_STATE "lamp/" DEVICE_ID "/state"
#define TOPIC_AVAIL "lamp/" DEVICE_ID "/online"

// ==================== TFT ====================
#define TFT_ROTATION 0  // 画面方向不对时改成 2
