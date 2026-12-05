#include <Arduino.h>
#include <WiFi.h>

#include "config.h"
#include "display.h"
#include "led_ctrl.h"
#include "mqtt_mgr.h"
#include "storage.h"
#include "wifi_mgr.h"

static MqttManager mqtt;
static Counts counts;
static String devId;
static String currentAction = "off";
static String lastSsid;
static bool lastMqtt = false;
static unsigned long lastHeartbeat = 0;

static bool btnDown = false;
static unsigned long btnStart = 0;

static void mqttPublishState(long seq) {
  mqtt.publishState(counts, currentAction, wifiMgr::currentSsid(), WiFi.RSSI(), seq, true);
}

static void onCommand(const String &action, long seq) {
  if (action == "status") {
    mqttPublishState(seq);
    return;
  }

  ledCtrl::setAction(action);

  if (action == "cyan") {
    counts.cyan++;
  } else if (action == "green") {
    counts.green++;
  } else if (action == "blue") {
    counts.blue++;
  } else if (action == "off") {
    counts.off++;
  }

  saveCounts(counts);
  display::updateCounts(counts);

  currentAction = action;
  lastHeartbeat = millis();
  Serial.printf("[cmd] %s seq=%ld\n", action.c_str(), seq);

  mqttPublishState(seq);
}

static void handleButton() {
  bool down = digitalRead(PIN_BUTTON) == LOW;
  if (down && !btnDown) {
    btnDown = true;
    btnStart = millis();
  } else if (!down) {
    btnDown = false;
  }

  if (btnDown && millis() - btnStart >= BUTTON_HOLD_MS) {
    btnDown = false;
    Serial.println("[btn] 长按触发，清除 WiFi 配置");
    display::updateWifi("RESET...");
    clearWifi();
    delay(500);
    ESP.restart();
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);

  storageBegin();
  devId = deviceId();
  counts = loadCounts();

  ledCtrl::begin();
  display::begin(devId, counts);

  Serial.printf("\n[boot] %s fw %s\n", devId.c_str(), FW_VERSION);

  wifiMgr::begin();
  mqtt.begin(devId);
  mqtt.setCommandHandler(onCommand);

  lastSsid = wifiMgr::currentSsid();
  display::updateWifi(lastSsid);
  lastHeartbeat = millis();
}

void loop() {
  wifiMgr::loop();
  mqtt.loop();
  handleButton();

  bool mqttNow = mqtt.connected();
  if (mqttNow != lastMqtt) {
    lastMqtt = mqttNow;
    display::updateLink(mqttNow);
    if (mqttNow) {
      mqttPublishState(0);
      lastHeartbeat = millis();
    }
  }

  String ssid = wifiMgr::currentSsid();
  if (ssid != lastSsid) {
    lastSsid = ssid;
    display::updateWifi(ssid);
  }

  if (mqttNow && millis() - lastHeartbeat >= MQTT_STATE_INTERVAL_MS) {
    lastHeartbeat = millis();
    mqttPublishState(0);
  }
}
