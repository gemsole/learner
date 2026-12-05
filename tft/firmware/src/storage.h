#pragma once

#include <Arduino.h>

struct Counts {
  uint32_t cyan = 0;
  uint32_t green = 0;
  uint32_t blue = 0;
  uint32_t off = 0;
};

void storageBegin();
String deviceId();

bool loadWifi(String &ssid, String &pass);
void saveWifi(const String &ssid, const String &pass);
void clearWifi();

Counts loadCounts();
void saveCounts(const Counts &counts);
