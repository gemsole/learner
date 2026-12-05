#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <TFT_eSPI.h>
#include <Adafruit_NeoPixel.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include "config.h"

TFT_eSPI tft;
Adafruit_NeoPixel rgb(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
WiFiManager wifiManager;
WiFiClientSecure tlsClient;
PubSubClient mqtt(tlsClient);
Preferences prefs;

bool lampOn = false;
uint32_t onCount = 0;
uint32_t offCount = 0;
uint32_t lastMqttAttempt = 0;
uint32_t wifiLostAt = 0;

void drawUI() {
  uint16_t colorOn = tft.color565(0, 229, 255);
  uint16_t colorOff = tft.color565(120, 132, 148);

  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);

  // 居中大号 ON / OFF
  tft.setTextFont(7);
  tft.setTextColor(lampOn ? colorOn : colorOff, TFT_BLACK);
  tft.drawString(lampOn ? "ON" : "OFF", tft.width() / 2, 50);

  // 下方当前 WiFi 名称
  tft.setTextFont(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  String ssid = (WiFi.status() == WL_CONNECTED) ? WiFi.SSID() : String("--");
  tft.drawString(ssid, tft.width() / 2, 108);

  // 底部亮/灭次数
  char buf[32];
  snprintf(buf, sizeof(buf), "ON %lu  OFF %lu", (unsigned long)onCount, (unsigned long)offCount);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString(buf, tft.width() / 2, 138);
}

void drawSetupScreen() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(4);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("WIFI SETUP", tft.width() / 2, 56);
  tft.setTextFont(2);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString(AP_SSID, tft.width() / 2, 96);
  tft.drawString(AP_PASS, tft.width() / 2, 116);
}

void publishState() {
  mqtt.publish(TOPIC_STATE, lampOn ? "on" : "off", true);
}

// count = true 时计入亮/灭次数（只有状态真正切换才计数）
void applyLamp(bool on, bool count) {
  bool changed = (on != lampOn);
  lampOn = on;

  if (count && changed) {
    if (on) onCount++; else offCount++;
    prefs.putUInt("on", onCount);
    prefs.putUInt("off", offCount);
  }

  rgb.setPixelColor(0, on ? rgb.Color(0, 229, 255) : 0);
  rgb.show();
  drawUI();

  if (mqtt.connected()) publishState();
}

void onMqttMessage(char *topic, byte *payload, unsigned int length) {
  if (strcmp(topic, TOPIC_CMD) != 0) return;

  String cmd;
  cmd.reserve(length);
  for (unsigned int i = 0; i < length; i++) cmd += (char)payload[i];
  cmd.trim();
  cmd.toLowerCase();

  if (cmd == "toggle") {
    applyLamp(!lampOn, true);
  } else if (cmd == "on") {
    applyLamp(true, true);
  } else if (cmd == "off") {
    applyLamp(false, true);
  } else if (cmd == "wifi_reset") {
    Serial.println("清除 WiFi 配置，重启进入配网");
    wifiManager.resetSettings();
    delay(300);
    ESP.restart();
  }
}

bool connectMqtt() {
  String clientId = String("esp32-") + DEVICE_ID;
  bool ok = mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASS,
                         TOPIC_AVAIL, 0, true, "offline");
  if (ok) {
    mqtt.publish(TOPIC_AVAIL, "online", true);
    mqtt.subscribe(TOPIC_CMD);
    publishState();
    Serial.println("MQTT 已连接");
  }
  return ok;
}

void setup() {
  Serial.begin(115200);
  delay(200);

  prefs.begin("lamp", false);
  onCount = prefs.getUInt("on", 0);
  offCount = prefs.getUInt("off", 0);

  rgb.begin();
  rgb.setBrightness(LED_BRIGHTNESS);
  rgb.clear();
  rgb.show();

  tft.init();
  tft.setRotation(TFT_ROTATION);
  drawSetupScreen();

  wifiManager.setConfigPortalTimeout(180);
  wifiManager.setConnectTimeout(20);
  if (!wifiManager.autoConnect(AP_SSID, AP_PASS)) {
    Serial.println("配网超时，重启");
    ESP.restart();
  }

  // 说明：setInsecure() 跳过证书校验，配置最省事。
  // 如需严格校验，改为 tlsClient.setCACert(ISRG_ROOT_X1) 并贴入 Let's Encrypt 根证书。
  tlsClient.setInsecure();
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(10);

  drawUI();
}

void loop() {
  if (!mqtt.connected()) {
    if (millis() - lastMqttAttempt >= 5000) {
      lastMqttAttempt = millis();
      connectMqtt();
    }
  } else {
    mqtt.loop();
  }

  // WiFi 长时间断开时重启，重启后会重新进入配网流程
  if (WiFi.status() == WL_CONNECTED) {
    wifiLostAt = 0;
  } else if (wifiLostAt == 0) {
    wifiLostAt = millis();
  } else if (millis() - wifiLostAt > 60000) {
    Serial.println("WiFi 长时间断开，重启");
    ESP.restart();
  }

  delay(10);
}
