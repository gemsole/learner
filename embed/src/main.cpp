#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

#include "cn_font.h"

// ---------------- 引脚 ----------------
static const int8_t PIN_TFT_CS   = 10;
static const int8_t PIN_TFT_DC   = 9;
static const int8_t PIN_TFT_RST  = 8;
static const int8_t PIN_TFT_SCLK = 12;
static const int8_t PIN_TFT_MOSI = 11;
static const int8_t PIN_BOOT     = 0;

// ---------------- 显示参数 ----------------
static const int16_t SCREEN_W = 128;
static const int16_t SCREEN_H = 160;
static const int16_t BAND_Y   = 68;   // 跑马灯区域顶部
static const int16_t BAND_H   = 24;   // 跑马灯区域高度
static const int16_t GLYPH_H  = 16;   // 中文字模高度

// ---------------- 网络与文字 ----------------
static const char*    AP_SSID      = "金金";
static const char*    DEFAULT_TEXT = "红旗让理想飞扬，愿你鸿运当头旗开得胜";
static const uint8_t  MAX_CHARS    = 100;
static const uint16_t MAX_BYTES    = 320;

// 速度档位：0 慢 / 1 较慢 / 2 快
static const char*    SPEED_NAME[3] = {"慢", "较慢", "快"};
static const uint8_t  SPEED_DIV[3]  = {3, 2, 1};   // 每 N 个节拍移动 1px
static const uint32_t TICK_MS       = 20;

Adafruit_ST7735 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
GFXcanvas16    band(SCREEN_W, BAND_H);
WebServer      server(80);
Preferences    prefs;

static String   g_text;
static int      g_speed   = 1;   // 默认较慢
static int32_t  g_scrollX = SCREEN_W;
static int32_t  g_textW   = 0;
static uint32_t g_lastTick  = 0;
static uint32_t g_tickCount = 0;

// ================= UTF-8 与字库 =================
static int decodeUtf8(const char* p, uint32_t& cp) {
  const uint8_t* u = (const uint8_t*)p;
  uint8_t c = u[0];
  if (c < 0x80) { cp = c; return 1; }
  if ((c & 0xE0) == 0xC0 && u[1]) {
    cp = ((c & 0x1F) << 6) | (u[1] & 0x3F);
    return 2;
  }
  if ((c & 0xF0) == 0xE0 && u[1] && u[2]) {
    cp = ((c & 0x0F) << 12) | ((u[1] & 0x3F) << 6) | (u[2] & 0x3F);
    return 3;
  }
  if ((c & 0xF8) == 0xF0 && u[1] && u[2] && u[3]) {
    cp = ((c & 0x07) << 18) | ((u[1] & 0x3F) << 12) | ((u[2] & 0x3F) << 6) | (u[3] & 0x3F);
    return 4;
  }
  cp = '?';
  return 1;
}

static int utf8CharCount(const String& s) {
  int n = 0;
  const char* p = s.c_str();
  while (*p) {
    uint32_t cp;
    p += decodeUtf8(p, cp);
    n++;
  }
  return n;
}

static const uint8_t* findGlyph(uint32_t cp) {
  if (cp > 0xFFFF) return nullptr;
  int lo = 0;
  int hi = CN_FONT_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    uint16_t v = CN_UNICODE[mid];
    if (v == cp) return CN_GLYPHS[mid];
    if (v < cp) lo = mid + 1;
    else        hi = mid - 1;
  }
  return nullptr;
}

static int32_t textWidth(const String& s) {
  int32_t w = 0;
  const char* p = s.c_str();
  while (*p) {
    uint32_t cp;
    p += decodeUtf8(p, cp);
    w += (cp < 0x80 ? 12 : 16) + 1;
  }
  return w;
}

// 把文字画到任意 Adafruit_GFX 目标（画布或屏幕）
static void drawText(Adafruit_GFX& g, int16_t x, int16_t y, const String& s, uint8_t asciiSize = 2) {
  const char* p = s.c_str();
  int16_t cx = x;
  while (*p) {
    uint32_t cp;
    p += decodeUtf8(p, cp);
    if (cp < 0x80) {
      g.setTextSize(asciiSize);
      g.setTextColor(ST77XX_WHITE);
      g.setCursor(cx, y + (GLYPH_H - 8 * asciiSize) / 2);
      g.write((uint8_t)cp);
      cx += 6 * asciiSize + 1;
    } else {
      const uint8_t* glyph = findGlyph(cp);
      if (glyph) {
        for (int row = 0; row < 16; row++) {
          uint16_t bits = ((uint16_t)glyph[row * 2] << 8) | glyph[row * 2 + 1];
          if (!bits) continue;
          for (int col = 0; col < 16; col++) {
            if (bits & (0x8000 >> col)) g.drawPixel(cx + col, y + row, ST77XX_WHITE);
          }
        }
      } else {
        g.drawRect(cx, y, 15, 15, 0x7BEF);  // 字库未收录：占位方框
      }
      cx += 17;
    }
  }
}

// ================= 显示刷新 =================
static void renderBand() {
  band.fillScreen(ST77XX_BLACK);
  drawText(band, (int16_t)g_scrollX, (BAND_H - GLYPH_H) / 2, g_text);
  tft.drawRGBBitmap(0, BAND_Y, band.getBuffer(), SCREEN_W, BAND_H);
}

static void resetScroll() {
  g_textW = textWidth(g_text);
  g_scrollX = SCREEN_W;
  renderBand();
}

static void drawStatus() {
  tft.fillRect(0, 0, SCREEN_W, 20, ST77XX_BLACK);
  String s = String("速度") + SPEED_NAME[g_speed];
  drawText(tft, 2, 2, s);
}

static void drawFooter() {
  tft.fillRect(0, SCREEN_H - 18, SCREEN_W, 18, ST77XX_BLACK);
  String s = String(AP_SSID) + " 192.168.1.1";
  drawText(tft, 2, SCREEN_H - 18, s, 1);
}

// ================= 按键与滚动 =================
static void handleButton() {
  static bool     prev   = HIGH;
  static uint32_t lastMs = 0;
  bool cur = digitalRead(PIN_BOOT);
  if (cur == LOW && prev == HIGH && millis() - lastMs > 250) {
    lastMs = millis();
    g_speed = (g_speed + 1) % 3;
    drawStatus();
    Serial.printf("速度切换：%s\n", SPEED_NAME[g_speed]);
  }
  prev = cur;
}

static void handleScroll() {
  uint32_t now = millis();
  if (now - g_lastTick < TICK_MS) return;
  g_lastTick = now;
  g_tickCount++;
  if (g_tickCount % SPEED_DIV[g_speed] != 0) return;

  g_scrollX--;
  if (g_scrollX + g_textW < 0) g_scrollX = SCREEN_W;
  renderBand();
}

// ================= 网页 =================
static String htmlEscape(const String& in) {
  String out;
  out.reserve(in.length() + 16);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    switch (c) {
      case '&':  out += "&amp;";  break;
      case '<':  out += "&lt;";   break;
      case '>':  out += "&gt;";   break;
      case '"':  out += "&quot;"; break;
      case '\'': out += "&#39;";  break;
      default:   out += c;
    }
  }
  return out;
}

static String buildPage(bool saved) {
  String esc = htmlEscape(g_text);
  String html;
  html.reserve(1500);
  html += R"HTML(<!DOCTYPE html><html lang="zh"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>跑马灯文字设置</title><style>)HTML";
  html += R"HTML(*{box-sizing:border-box}body{margin:0;padding:24px;font-family:system-ui,"PingFang SC","Microsoft YaHei",sans-serif;background:#0f1115;color:#e8e8ea}h1{font-size:18px;margin:0 0 16px}.card{background:#171a21;border:1px solid #2a2f3a;border-radius:12px;padding:16px}textarea{width:100%;height:96px;padding:12px;border-radius:8px;border:1px solid #2a2f3a;background:#0f1115;color:#e8e8ea;font-size:16px;resize:vertical}button{margin-top:12px;width:100%;padding:12px;border:0;border-radius:8px;background:#0fdc78;color:#004d26;font-size:16px;font-weight:600}.tip{margin-top:12px;font-size:13px;color:#8b93a7}.ok{margin-top:12px;font-size:14px;color:#0fdc78}.cur{margin-top:16px;font-size:13px;color:#8b93a7;word-break:break-all})HTML";
  html += R"HTML(</style></head><body><h1>跑马灯文字</h1><form method="post" action="/set" class="card"><textarea name="text" maxlength="100" placeholder="输入要显示的文字">)HTML";
  html += esc;
  html += R"HTML(</textarea><button type="submit">保存并显示</button><div class="tip">最多 100 个字 · 保存后立即生效 · 断电记忆</div>)HTML";
  if (saved) html += R"HTML(<div class="ok">已保存，屏幕已更新</div>)HTML";
  html += R"HTML(</form><div class="cur">当前：)HTML";
  html += esc;
  html += R"HTML(</div></body></html>)HTML";
  return html;
}

static void handleRoot() {
  server.send(200, "text/html; charset=utf-8", buildPage(server.hasArg("ok")));
}

static void handleSet() {
  if (!server.hasArg("text")) {
    server.send(400, "text/html; charset=utf-8", "<meta charset='utf-8'><p>缺少文字参数</p><a href='/'>返回</a>");
    return;
  }
  String t = server.arg("text");
  t.trim();
  if (t.length() == 0 || t.length() > MAX_BYTES || utf8CharCount(t) > MAX_CHARS) {
    server.send(400, "text/html; charset=utf-8",
                String("<meta charset='utf-8'><p>文字为空或超过 ") + MAX_CHARS + " 个字</p><a href='/'>返回</a>");
    return;
  }
  g_text = t;
  prefs.putString("text", g_text);
  resetScroll();
  drawStatus();
  Serial.printf("文字已更新：%s\n", g_text.c_str());
  server.sendHeader("Location", "/?ok=1");
  server.send(303, "text/plain", "");
}

// ================= 初始化 =================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  delay(100);

  prefs.begin("marquee", false);
  g_text = prefs.getString("text", DEFAULT_TEXT);
  if (g_text.length() == 0) g_text = DEFAULT_TEXT;
  Serial.printf("当前文字：%s\n", g_text.c_str());

  SPI.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, -1);
  tft.initR(INITR_BLACKTAB);   // 128x160；若画面偏移或花边可改 INITR_GREENTAB
  tft.setRotation(0);
  tft.setTextWrap(false);
  band.setTextWrap(false);
  tft.fillScreen(ST77XX_BLACK);

  resetScroll();
  drawStatus();
  drawFooter();

  WiFi.mode(WIFI_AP);
  bool apOk = WiFi.softAP(AP_SSID);   // 开放热点，无密码
  Serial.printf("热点：%s  %s  访问：http://%s\n",
                AP_SSID, apOk ? "已启动" : "启动失败",
                WiFi.softAPIP().toString().c_str());

  server.on("/", HTTP_GET, handleRoot);
  server.on("/set", HTTP_POST, handleSet);
  server.onNotFound(handleRoot);
  server.begin();
}

void loop() {
  server.handleClient();
  handleButton();
  handleScroll();
}
