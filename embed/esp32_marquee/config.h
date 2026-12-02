#pragma once
#include <Arduino.h>

// ==================== 用户配置区（只改这里） ====================

// ---- TFT 接线：屏幕引脚 -> ESP32-S3 GPIO ----
#define PIN_TFT_SCLK  12   // CLK
#define PIN_TFT_MOSI  11   // SDA
#define PIN_TFT_CS    10   // CS
#define PIN_TFT_DC     9   // RS
#define PIN_TFT_RST    8   // RST
// 说明：避免使用 GPIO19/20(USB)、43/44(UART0)、0/3/45/46(启动脚)、33~37(PSRAM)

// ---- 屏幕方向：0/1/2/3 ----
#define SCREEN_ROTATION 0

// ---- ST7735 面板变体：花屏/波浪纹/边缘彩条时依次换一个再编译 ----
#define ST7735_GREENTAB
// #define ST7735_BLACKTAB
// #define ST7735_REDTAB
// #define ST7735_GREENTAB2
// #define ST7735_GREENTAB3

// ---- 偏色修正 ----
#define TFT_RGB_ORDER TFT_RGB   // 整体发蓝/红蓝互换 -> 改成 TFT_BGR
#define SCREEN_INVERT 0         // 黑白反色 -> 改成 1

// ---- WiFi 热点 ----
#define AP_SSID  "ESP32_Display_Control"
#define AP_PASS  "12345678"      // 至少 8 位；留空字符串则开放热点
#define MDNS_HOST "esp32"        // 浏览器访问 http://esp32.local

// ---- 首次上电的默认显示 ----
#define DEFAULT_TEXT  "欢迎使用 ESP32 文字轮播屏"
#define DEFAULT_SPEED 42          // px/s，范围 5~120
#define DEFAULT_SIZE  24          // 16 或 24
#define DEFAULT_FG    "#22D3EE"   // 文字色
#define DEFAULT_BG    "#0B0F14"   // 背景色

// ---- 运行参数 ----
#define MAX_TEXT_LEN     120      // 最多字符数（按 UTF-8 字符计）
#define FRAME_INTERVAL_MS 33      // 约 30fps
#define SCROLL_GAP        24      // 循环首尾间距(px)
#define SAVE_DELAY_MS     1500    // 参数写 NVS 防抖

// ==================== 以下为 TFT_eSPI 免改库配置 ====================
#define USER_SETUP_LOADED
#define ST7735_DRIVER
#define TFT_WIDTH  128
#define TFT_HEIGHT 160

#define TFT_MISO -1
#define TFT_MOSI PIN_TFT_MOSI
#define TFT_SCLK PIN_TFT_SCLK
#define TFT_CS   PIN_TFT_CS
#define TFT_DC   PIN_TFT_DC
#define TFT_RST  PIN_TFT_RST

#define LOAD_GLCD
// ST7735 推荐 27MHz；若你的模块/排线较短可尝试 40000000
#define SPI_FREQUENCY 27000000

#define SCREEN_W TFT_WIDTH
#define SCREEN_H TFT_HEIGHT

// ==================== 工具函数 ====================
inline uint16_t rgb565FromHex(uint32_t hex) {
  uint8_t r = (hex >> 16) & 0xFF;
  uint8_t g = (hex >> 8) & 0xFF;
  uint8_t b = hex & 0xFF;
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
