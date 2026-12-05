#pragma once

#include <Arduino.h>

namespace wifiMgr {
void begin();
void loop();
bool portalActive();
bool staConnected();
String currentSsid();
String apSsid();
String localIp();
}  // namespace wifiMgr
