#pragma once

// ======================= 设备信息 =======================
#define FW_VERSION "1.0.0"

// ================= TFT ST7735 1.8" 128x160 =================
// 模块只有 VCC/GND/NC/CLK/SDA/RS/RST/CS，无 MISO、无背光脚
#define PIN_TFT_SCK 12
#define PIN_TFT_MOSI 11
#define PIN_TFT_CS 10
#define PIN_TFT_DC 9
#define PIN_TFT_RST 8

// 个别批次屏幕存在像素偏移，按实际显示效果微调：常见 0/0、0/1、2/1
#define TFT_COL_OFFSET 0
#define TFT_ROW_OFFSET 0

// ======================= WS2812 =======================
#define PIN_LED 48
#define LED_COUNT 1
#define LED_BRIGHTNESS 120  // 0-255，限制亮度可降低发热与电流

// ======================= 配网按键 =======================
#define PIN_BUTTON 0          // 板载 BOOT
#define BUTTON_HOLD_MS 5000   // 长按 5 秒清除 WiFi 并进入配网

// ======================= WiFi =======================
#define AP_SUFFIX "_Setup"
#define STA_CONNECT_TIMEOUT_MS 15000
#define STA_RETRY_MS 10000

// ======================= MQTT =======================
// 部署完成后改成自己的公网服务器与账号
#define MQTT_HOST "broker.example.com"
#define MQTT_PORT 1883
#define MQTT_USER "esp32"
#define MQTT_PASS "blank"
#define MQTT_KEEPALIVE_SEC 30
#define MQTT_STATE_INTERVAL_MS 30000
#define MQTT_RETRY_MS 5000
#define MQTT_BUFFER_SIZE 512
