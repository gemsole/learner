#pragma once

#include <Arduino.h>

#include "storage.h"

namespace display {
void begin(const String &deviceId, const Counts &counts);
void updateCounts(const Counts &counts);
void updateWifi(const String &ssid);
void updateLink(bool mqttConnected);
}  // namespace display
