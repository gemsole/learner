#include "display.h"

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

#include "cn_font.h"
#include "config.h"

static Adafruit_ST7735 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

#define RGB(r, g, b) tft.color565(r, g, b)
#define C_BG RGB(10, 15, 20)
#define C_TOPBAR RGB(16, 24, 32)
#define C_PANEL RGB(20, 27, 35)
#define C_TEXT RGB(231, 238, 246)
#define C_NUM RGB(242, 246, 250)
#define C_DIM RGB(143, 163, 184)
#define C_DIV RGB(38, 48, 60)
#define C_GRAY RGB(107, 114, 128)

// 布局：顶部 20px 状态条 + 中部 2x2（54px 单元格）+ 底部 22px WiFi 条
static const int16_t TOP_H = 20;
static const int16_t BOT_Y = 138;
static const int16_t CELL_W = 59;
static const int16_t CELL_H = 54;
static const int16_t CELL_X[2] = {3, 66};
static const int16_t CELL_Y[2] = {24, 82};

static void drawCN(int16_t x, int16_t y, const char *text, uint16_t color) {
  const uint8_t *p = (const uint8_t *)text;
  int16_t cx = x;
  while (*p) {
    uint32_t cp = 0;
    int len = 1;
    if (*p < 0x80) {
      cp = *p;
    } else if ((*p & 0xE0) == 0xC0 && p[1]) {
      cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
      len = 2;
    } else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) {
      cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
      len = 3;
    }
    const uint8_t *bits = nullptr;
    for (uint8_t i = 0; i < CN_GLYPH_COUNT; i++) {
      if (CN_GLYPHS[i].cp == cp) {
        bits = CN_GLYPHS[i].bits;
        break;
      }
    }
    if (bits) {
      for (int8_t row = 0; row < CN_FONT_H; row++) {
        uint16_t v = ((uint16_t)bits[row * 2] << 8) | bits[row * 2 + 1];
        for (int8_t col = 0; col < CN_FONT_W; col++) {
          if (v & (1 << (CN_FONT_W - 1 - col))) {
            tft.drawPixel(cx + col, y + row, color);
          }
        }
      }
      cx += CN_FONT_W;
    } else if (cp < 0x80) {
      tft.setTextSize(1);
      tft.setTextColor(color);
      tft.setCursor(cx, y);
      tft.write((char)cp);
      cx += 6;
    }
    p += len;
  }
}

static void drawCountValue(uint8_t index, uint32_t value) {
  int16_t x = CELL_X[index % 2];
  int16_t y = CELL_Y[index / 2];

  char buf[12];
  snprintf(buf, sizeof(buf), "%lu", (unsigned long)value);

  tft.fillRect(x + 4, y + 24, CELL_W - 6, 28, C_PANEL);

  uint8_t size = strlen(buf) >= 5 ? 1 : 2;
  int16_t w = strlen(buf) * 6 * size;
  int16_t sx = x + CELL_W - 5 - w;
  int16_t sy = y + (size == 2 ? 27 : 32);

  tft.setTextSize(size);
  tft.setTextColor(C_NUM);
  tft.setCursor(sx, sy);
  tft.print(buf);
  tft.setTextSize(1);
}

static void drawCellBase(uint8_t index, const char *label, uint8_t r, uint8_t g, uint8_t b) {
  int16_t x = CELL_X[index % 2];
  int16_t y = CELL_Y[index / 2];
  tft.fillRect(x, y, CELL_W, CELL_H, C_PANEL);
  tft.fillRect(x, y, 3, CELL_H, RGB(r, g, b));
  drawCN(x + 7, y + 8, label, C_TEXT);
}

namespace display {

void begin(const String &deviceId, const Counts &counts) {
  SPI.begin(PIN_TFT_SCK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(0);
#if (TFT_COL_OFFSET != 0) || (TFT_ROW_OFFSET != 0)
  tft.setColRowStart(TFT_COL_OFFSET, TFT_ROW_OFFSET);
#endif
  tft.fillScreen(C_BG);

  // 顶部状态条
  tft.fillRect(0, 0, 128, TOP_H, C_TOPBAR);
  tft.drawFastHLine(0, TOP_H, 128, C_DIV);
  tft.setTextSize(1);
  tft.setTextColor(C_DIM);
  tft.setCursor(4, 6);
  tft.print(deviceId);
  tft.fillCircle(118, 10, 3, C_GRAY);

  // 四个统计单元格
  drawCellBase(0, "青色点亮", 34, 211, 238);
  drawCellBase(1, "绿色点亮", 34, 197, 94);
  drawCellBase(2, "蓝色点亮", 59, 130, 246);
  drawCellBase(3, "灯光熄灭", 107, 114, 128);

  // 底部 WiFi 条
  tft.drawFastHLine(0, BOT_Y, 128, C_DIV);
  tft.setTextColor(C_DIM);
  tft.setCursor(4, 146);
  tft.print("WiFi");
  tft.setTextColor(C_TEXT);
  tft.setCursor(31, 146);
  tft.print("-");

  updateCounts(counts);
}

void updateCounts(const Counts &counts) {
  drawCountValue(0, counts.cyan);
  drawCountValue(1, counts.green);
  drawCountValue(2, counts.blue);
  drawCountValue(3, counts.off);
}

void updateWifi(const String &ssid) {
  String s = ssid;
  if (s.length() > 16) {
    s = s.substring(0, 16);
  }
  tft.fillRect(0, BOT_Y + 1, 128, 160 - BOT_Y - 1, C_BG);
  tft.drawFastHLine(0, BOT_Y, 128, C_DIV);
  tft.setTextSize(1);
  tft.setTextColor(C_DIM);
  tft.setCursor(4, 146);
  tft.print("WiFi");
  tft.setTextColor(C_TEXT);
  tft.setCursor(31, 146);
  tft.print(s.isEmpty() ? "-" : s);
}

void updateLink(bool mqttConnected) {
  tft.fillCircle(118, 10, 4, C_TOPBAR);
  tft.fillCircle(118, 10, 3, mqttConnected ? RGB(34, 197, 94) : C_GRAY);
}

}  // namespace display
