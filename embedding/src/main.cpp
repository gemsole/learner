/*
 * ESP32-S3 (N16R8) + ST7735S 1.8" TFT (128x160) 中文滚动字幕
 *
 * 功能:
 *   1. STA 模式连家里路由器，手机浏览器访问板子 IP 即可改字幕
 *   2. 中文用 GB2312 全量点阵字库(32x32, 7445 字) + ASCII 半角，任意常用汉字都能显示
 *   3. WiFi 账号在 include/wifi_secret.h；文字存 NVS，断电重启不丢
 *
 * 接线见「接线说明.md」
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <TFT_eSPI.h>

#include "wifi_secret.h"
#include "web_page.h"
#include "cn_font_gb2312.h"

// ==================== 画面参数（按需调整） ====================
#define SCR_W        160     // 横屏宽度
#define SCR_H        128     // 横屏高度
#define TEXT_Y       48      // 文字顶部 Y，居中 = (128-32)/2
#define TAIL_GAP     48      // 一轮走完后的额外留白
#define STEP_MS      22      // 每移动 1 像素的毫秒数
#define BG_COLOR     0x1020  // 深酒红 RGB565 (R16,G4,B4)
// =============================================================

#define MAX_CHARS        128      // 最多显示的字符数
#define MAX_TEXT_BYTES   512      // NVS 里最多存的 UTF-8 字节
#define SLOT_ASCII       0x8000   // 半角字符标记位
#define SLOT_MISSING     0xFFFE   // 字库里没有的字

static const char *DEFAULT_TEXT = "愿你鸿运当头旗开得胜，红旗让理想飞扬";

TFT_eSPI    tft;
TFT_eSprite view(&tft);
WebServer   server(80);
Preferences prefs;

static uint16_t gRowColor[CN_FONT_H];   // 每一行的文字颜色（竖直渐变）
static uint16_t gSlot[MAX_CHARS];       // 每个字符的字模槽位
static uint8_t  gWidth[MAX_CHARS];      // 每个字符的宽度（汉字 32 / 半角 17）
static int32_t  gXPos[MAX_CHARS];       // 每个字符在整条字幕里的起始 X
static int      gCount = 0;
static int32_t  gTotalW = 0;
static uint32_t gPeriod = 0;
static uint32_t gPos = 0;
static uint32_t gLastMs = 0;

static String gText;
static bool   gJustSaved = false;

// ---------------- UTF-8 ----------------
static uint32_t utf8Next(const char *&p) {
  uint8_t c = (uint8_t)*p++;
  if (c < 0x80) return c;

  uint32_t cp;
  if ((c & 0xE0) == 0xC0)      cp = c & 0x1F;
  else if ((c & 0xF0) == 0xE0) cp = c & 0x0F;
  else if ((c & 0xF8) == 0xF0) cp = c & 0x07;
  else                         return 0xFFFD;

  while (((uint8_t)*p & 0xC0) == 0x80) {
    cp = (cp << 6) | ((uint8_t)*p++ & 0x3F);
  }
  return cp;
}

static int utf8Len(uint8_t c) {
  if (c < 0x80) return 1;
  if ((c & 0xE0) == 0xC0) return 2;
  if ((c & 0xF0) == 0xE0) return 3;
  if ((c & 0xF8) == 0xF0) return 4;
  return 1;
}

// 按 UTF-8 边界截断，避免把汉字切成半个
static String utf8Truncate(const String &s, size_t maxBytes) {
  if (s.length() <= maxBytes) return s;
  size_t i = 0;
  while (i < s.length()) {
    int n = utf8Len((uint8_t)s[i]);
    if (i + n > maxBytes) break;
    i += n;
  }
  return s.substring(0, i);
}

// 换行/制表等控制字符换成一个空格，避免出现空槽
static String sanitize(const String &in) {
  String out;
  out.reserve(in.length());
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    uint8_t u = (uint8_t)c;
    if (u == '\r' || u == '\n' || u == '\t') out += ' ';
    else if (u >= 0x20) out += c;
  }
  out.trim();
  return out;
}

// ---------------- 字模查找：二分 ----------------
static int16_t findGlyphSlot(uint32_t cp) {
  int lo = 0, hi = CN_GLYPH_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    if (CN_UNI[mid] == cp) return (int16_t)mid;
    if (CN_UNI[mid] < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

// ---------------- 排版 ----------------
static void rebuildText() {
  gCount = 0;
  gTotalW = 0;

  const char *p = gText.c_str();
  while (*p && gCount < MAX_CHARS) {
    uint32_t cp = utf8Next(p);
    uint16_t slot;
    uint8_t w;

    if (cp >= 0x20 && cp <= 0x7E) {              // 半角 ASCII
      slot = SLOT_ASCII | (uint16_t)(cp - 0x20);
      w = ASCII_FONT_W;
    } else {
      int16_t s = findGlyphSlot(cp);
      slot = (s >= 0) ? (uint16_t)s : SLOT_MISSING;
      w = CN_FONT_W;
    }

    gSlot[gCount] = slot;
    gWidth[gCount] = w;
    gXPos[gCount] = gTotalW;
    gTotalW += w;
    gCount++;
  }

  gPeriod = (uint32_t)gTotalW + SCR_W + TAIL_GAP;
  gPos = 0;
}

// ---------------- 画一个字符 ----------------
static void drawGlyphAt(int32_t gx, uint16_t slot) {
  if (slot == SLOT_MISSING) {  // 字库外的生僻字：画空心框提示，而不是乱码
    int32_t sx = gx < 0 ? 0 : gx;
    int32_t ex = gx + CN_FONT_W - 1;
    if (ex > SCR_W - 1) ex = SCR_W - 1;
    if (ex - sx > 4) view.drawRect(sx + 2, 6, ex - sx - 3, CN_FONT_H - 13, gRowColor[CN_FONT_H / 2]);
    return;
  }

  const uint8_t *bits;
  int w, rowBytes;
  if (slot & SLOT_ASCII) {
    bits = ASCII_BITS + (uint32_t)(slot & 0x7FFF) * ASCII_GLYPH_BYTES;
    w = ASCII_FONT_W;
    rowBytes = ASCII_ROW_BYTES;
  } else {
    bits = CN_BITS + (uint32_t)slot * CN_FONT_GLYPH_BYTES;
    w = CN_FONT_W;
    rowBytes = CN_FONT_ROW_BYTES;
  }

  for (int y = 0; y < CN_FONT_H; y++) {
    const uint8_t *row = bits + y * rowBytes;
    uint16_t color = gRowColor[y];
    int bx = 0;
    // 逐行把连续的笔画段合并成横线，比逐点亮快很多
    while (bx < w) {
      while (bx < w && !(row[bx >> 3] & (0x80 >> (bx & 7)))) bx++;
      int start = bx;
      while (bx < w && (row[bx >> 3] & (0x80 >> (bx & 7)))) bx++;
      if (bx == start) break;

      int32_t sx = gx + start;
      int32_t ex = gx + bx - 1;
      if (ex < 0 || sx >= SCR_W) continue;
      if (sx < 0) sx = 0;
      if (ex > SCR_W - 1) ex = SCR_W - 1;
      if (ex >= sx) view.drawFastHLine(sx, y, ex - sx + 1, color);
    }
  }
}

static void drawFrame() {
  view.fillSprite(BG_COLOR);

  int32_t x0 = (int32_t)SCR_W - (int32_t)gPos;
  for (int i = 0; i < gCount; i++) {
    int32_t gx = x0 + gXPos[i];
    if (gx >= SCR_W) break;
    if (gx + gWidth[i] <= 0) continue;
    drawGlyphAt(gx, gSlot[i]);
  }
}

// ---------------- 文字存取 ----------------
static void applyText(const String &t, bool persist) {
  gText = t;
  if (persist) prefs.putString("text", gText);
  rebuildText();
}

// ---------------- 网页 ----------------
static String htmlEscape(const String &in) {
  String out;
  out.reserve(in.length() + 16);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '&') out += F("&amp;");
    else if (c == '<') out += F("&lt;");
    else if (c == '>') out += F("&gt;");
    else if (c == '"') out += F("&quot;");
    else out += c;
  }
  return out;
}

static void handleRoot() {
  String page;
  page.reserve(2048);
  page += WEB_PAGE_HEAD;
  if (gJustSaved) {
    page += "<div class=\"ok\">已更新，屏幕正在显示新内容</div>";
    gJustSaved = false;
  }
  page += WEB_PAGE_FORM_OPEN;
  page += htmlEscape(gText);
  page += WEB_PAGE_FORM_CLOSE;
  server.send(200, "text/html; charset=utf-8", page);
}

static void handleSet() {
  if (!server.hasArg("text")) {
    server.send(400, "text/html; charset=utf-8",
                F("<meta charset=utf-8>缺少内容，<a href=/>返回</a>"));
    return;
  }

  String t = sanitize(server.arg("text"));
  t = utf8Truncate(t, MAX_TEXT_BYTES);
  if (t.length() == 0) {
    server.send(400, "text/html; charset=utf-8",
                F("<meta charset=utf-8>内容不能为空，<a href=/>返回</a>"));
    return;
  }

  applyText(t, true);
  gJustSaved = true;
  Serial.printf("[web] 新文字 (%u 字节): %s\n", (unsigned)t.length(), t.c_str());

  server.sendHeader("Location", "/");
  server.send(303, "text/plain", "");
}

// ---------------- WiFi ----------------
static bool connectWiFi() {
  if (strcmp(WIFI_SSID, "YOUR_WIFI_NAME") == 0) {
    Serial.println("[wifi] 还没有填写 include/wifi_secret.h 里的 WIFI_SSID / WIFI_PASS");
    return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.printf("[wifi] 正在连接 %s ", WIFI_SSID);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) {  // 最多 20 秒
    delay(500);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("[wifi] 已连接，IP: %s\n", WiFi.localIP().toString().c_str());
    return true;
  }

  Serial.println("[wifi] 连接失败：检查名称/密码是否为 2.4GHz、信号是否够");
  return false;
}

// ---------------- 开机信息 ----------------
static void showBootInfo(bool wifiOk) {
  tft.fillScreen(BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, BG_COLOR);
  if (wifiOk) {
    tft.drawString("WiFi OK", SCR_W / 2, SCR_H / 2 - 30, 2);
    tft.drawString(WiFi.localIP().toString(), SCR_W / 2, SCR_H / 2 + 2, 4);
    tft.drawString("browser, same WiFi", SCR_W / 2, SCR_H / 2 + 30, 2);
  } else {
    tft.drawString("WiFi FAILED", SCR_W / 2, SCR_H / 2 - 10, 4);
    tft.drawString("check wifi_secret.h", SCR_W / 2, SCR_H / 2 + 22, 2);
  }
  delay(2600);
  tft.fillScreen(BG_COLOR);
}

void setup() {
  Serial.begin(115200);
  delay(200);

#ifdef TFT_BL
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
#endif

  tft.init();
  tft.setRotation(1);           // 横屏 160x128；方向反了改成 3
  tft.fillScreen(BG_COLOR);

  // 文字颜色：从上到下 金黄 -> 橙红
  for (int y = 0; y < CN_FONT_H; y++) {
    float t = (float)y / (CN_FONT_H - 1);
    gRowColor[y] = tft.color565(255, (uint8_t)(243 - 153 * t), (uint8_t)(176 - 136 * t));
  }

  view.setColorDepth(16);
  view.createSprite(SCR_W, CN_FONT_H);
  view.setTextDatum(TL_DATUM);

  // 读上次保存的文字
  prefs.begin("marquee", false);
  gText = prefs.getString("text", DEFAULT_TEXT);
  if (gText.length() == 0) gText = DEFAULT_TEXT;
  rebuildText();
  Serial.printf("[nvs] 启动文字: %s\n", gText.c_str());

  bool wifiOk = connectWiFi();
  showBootInfo(wifiOk);

  if (wifiOk) {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/set", HTTP_POST, handleSet);
    server.onNotFound([]() { server.send(404, "text/plain", "404"); });
    server.begin();
    Serial.printf("[web] 打开 http://%s/\n", WiFi.localIP().toString().c_str());
  }

  gLastMs = millis();
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) server.handleClient();

  uint32_t now = millis();
  if (now - gLastMs < STEP_MS) return;

  gLastMs += STEP_MS;
  if (now - gLastMs > 200) gLastMs = now;   // 落后太多（比如刚开机）就重新对齐

  if (gCount == 0) return;

  drawFrame();
  view.pushSprite(0, TEXT_Y);

  if (++gPos >= gPeriod) gPos = 0;
}
