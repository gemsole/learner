/*
 * ESP32-S3 / ST7735 128x160 手机可控文字轮播屏
 * 依赖库：TFT_eSPI（Arduino IDE 库管理器安装）
 * 详见同目录「使用指南.md」
 */
#include "config.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <TFT_eSPI.h>

#include "font.h"
#include "display.h"
#include "webui.h"

Marquee    screen;
WebServer  server(80);
Preferences prefs;

String   gText;
uint8_t  gSpeed = DEFAULT_SPEED;
uint8_t  gSize  = DEFAULT_SIZE;
uint32_t gFg    = 0x22D3EE;
uint32_t gBg    = 0x0B0F14;

bool     gSavePending = false;
uint32_t gSaveAt = 0;

// ---------------- 工具 ----------------

static String truncateUtf8(const String& s, size_t maxChars) {
  size_t i = 0, n = 0;
  while (i < s.length() && n < maxChars) {
    uint8_t c = (uint8_t)s[i];
    size_t len = (c < 0x80) ? 1 : ((c & 0xE0) == 0xC0 ? 2 : ((c & 0xF0) == 0xE0 ? 3 : 4));
    if (i + len > s.length()) break;
    i += len;
    n++;
  }
  return s.substring(0, i);
}

static String jsonEscape(const String& s) {
  String o;
  o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

static String hex6(uint32_t v) {
  char b[8];
  snprintf(b, sizeof(b), "#%06X", (unsigned)(v & 0xFFFFFF));
  return String(b);
}

static bool parseHex(const String& s, uint32_t& out) {
  if (s.length() != 7 || s[0] != '#') return false;
  char* end = nullptr;
  unsigned long v = strtoul(s.c_str() + 1, &end, 16);
  if (!end || *end != 0) return false;
  out = (uint32_t)(v & 0xFFFFFF);
  return true;
}

// ---------------- 持久化 ----------------

static void loadPrefs() {
  prefs.begin("marquee", false);
  gText  = prefs.getString("text", DEFAULT_TEXT);
  gSpeed = prefs.getUChar("speed", DEFAULT_SPEED);
  gSize  = prefs.getUChar("size", DEFAULT_SIZE);
  gFg    = prefs.getUInt("fg", 0x22D3EE);
  gBg    = prefs.getUInt("bg", 0x0B0F14);

  if (gText.length() == 0) gText = DEFAULT_TEXT;
  if (gSize != 16 && gSize != 24) gSize = DEFAULT_SIZE;
  if (gSpeed < 5 || gSpeed > 120) gSpeed = DEFAULT_SPEED;
  if (gFg > 0xFFFFFF) gFg = 0x22D3EE;
  if (gBg > 0xFFFFFF) gBg = 0x0B0F14;
}

static void savePrefs() {
  prefs.putString("text", gText);
  prefs.putUChar("speed", gSpeed);
  prefs.putUChar("size", gSize);
  prefs.putUInt("fg", gFg);
  prefs.putUInt("bg", gBg);
  gSavePending = false;
  Serial.println("[nvs] saved");
}

static void requestSave() {
  gSavePending = true;
  gSaveAt = millis();
}

// ---------------- HTTP ----------------

static void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

static void handleState() {
  String j = "{\"text\":\"" + jsonEscape(gText) + "\""
             ",\"speed\":" + String(gSpeed) +
             ",\"size\":" + String(gSize) +
             ",\"fg\":\"" + hex6(gFg) + "\"" +
             ",\"bg\":\"" + hex6(gBg) + "\"" +
             ",\"clients\":" + String(WiFi.softAPgetStationNum()) +
             ",\"font\":" + (screen.fontReady() ? "true" : "false") +
             ",\"ip\":\"" + WiFi.softAPIP().toString() + "\"}";
  server.send(200, "application/json", j);
}

static void handleText() {
  String t = server.arg("text");
  t.trim();
  if (t.length() == 0) {
    server.send(400, "application/json", "{\"ok\":false,\"err\":\"empty\"}");
    return;
  }
  gText = truncateUtf8(t, MAX_TEXT_LEN);
  screen.setText(gText);
  savePrefs();
  Serial.println("[web] text updated");
  server.send(200, "application/json", "{\"ok\":true}");
}

static void handleStyle() {
  uint32_t fg = gFg, bg = gBg;

  if (server.hasArg("speed")) gSpeed = (uint8_t)constrain(server.arg("speed").toInt(), 5, 120);
  if (server.hasArg("size"))  gSize  = (server.arg("size").toInt() == 16) ? 16 : 24;
  if (server.hasArg("fg") && parseHex(server.arg("fg"), fg)) gFg = fg;
  if (server.hasArg("bg") && parseHex(server.arg("bg"), bg)) gBg = bg;

  screen.setStyle(gSize, rgb565FromHex(gFg), rgb565FromHex(gBg), gSpeed);
  requestSave();
  server.send(200, "application/json", "{\"ok\":true}");
}

// ---------------- 初始化 ----------------

static void startNetwork() {
  WiFi.mode(WIFI_AP);
  if (strlen(AP_PASS) >= 8) WiFi.softAP(AP_SSID, AP_PASS, 1, 0, 8);
  else                      WiFi.softAP(AP_SSID, NULL, 1, 0, 8);
  WiFi.setSleep(true);

  if (MDNS.begin(MDNS_HOST)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("[mdns] http://%s.local\n", MDNS_HOST);
  }
  Serial.printf("[ap] ssid=%s ip=%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
}

void setup() {
  Serial.begin(115200);
  Serial.println();

  if (!LittleFS.begin(true)) {
    Serial.println("[fs] LittleFS mount failed");
  }

  loadPrefs();

  if (!screen.begin(gText, gSize, rgb565FromHex(gFg), rgb565FromHex(gBg), gSpeed)) {
    Serial.println("[tft] font missing, upload /data to LittleFS");
  }

  startNetwork();

  server.on("/", handleRoot);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/text", HTTP_POST, handleText);
  server.on("/api/style", HTTP_POST, handleStyle);
  server.on("/favicon.ico", HTTP_GET, []() { server.send(204); });
  server.onNotFound([]() {
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
  });
  server.begin();
  Serial.println("[http] server started");
}

void loop() {
  server.handleClient();
  screen.tick(millis());

  if (gSavePending && (millis() - gSaveAt > SAVE_DELAY_MS)) {
    savePrefs();
  }

  delay(1);
}
