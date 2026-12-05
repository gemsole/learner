#include "storage.h"

#include <Preferences.h>

static Preferences prefs;
static String g_deviceId;

// 由芯片出厂 MAC 生成永久编号：ESP32-XXXXXX
static String makeDeviceId() {
  uint64_t mac = ESP.getEfuseMac();
  uint32_t shortId = (uint32_t)(mac & 0xFFFFFF);
  char buf[16];
  snprintf(buf, sizeof(buf), "ESP32-%06X", shortId);
  return String(buf);
}

void storageBegin() {
  prefs.begin("dev", false);
  g_deviceId = prefs.getString("id", "");
  if (g_deviceId.isEmpty()) {
    g_deviceId = makeDeviceId();
    prefs.putString("id", g_deviceId);
  }
  prefs.end();
}

String deviceId() { return g_deviceId; }

bool loadWifi(String &ssid, String &pass) {
  prefs.begin("wifi", true);
  ssid = prefs.getString("ssid", "");
  pass = prefs.getString("pass", "");
  prefs.end();
  return !ssid.isEmpty();
}

void saveWifi(const String &ssid, const String &pass) {
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
}

void clearWifi() {
  prefs.begin("wifi", false);
  prefs.clear();
  prefs.end();
}

Counts loadCounts() {
  Counts c;
  prefs.begin("stats", true);
  c.cyan = prefs.getULong("cyan", 0);
  c.green = prefs.getULong("green", 0);
  c.blue = prefs.getULong("blue", 0);
  c.off = prefs.getULong("off", 0);
  prefs.end();
  return c;
}

void saveCounts(const Counts &counts) {
  prefs.begin("stats", false);
  prefs.putULong("cyan", counts.cyan);
  prefs.putULong("green", counts.green);
  prefs.putULong("blue", counts.blue);
  prefs.putULong("off", counts.off);
  prefs.end();
}
