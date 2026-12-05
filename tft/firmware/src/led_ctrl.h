#pragma once

#include <Arduino.h>

namespace ledCtrl {
void begin();
void setAction(const String &action);
}  // namespace ledCtrl
