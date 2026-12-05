#include "led_ctrl.h"

#include <Adafruit_NeoPixel.h>

#include "config.h"

static Adafruit_NeoPixel strip(LED_COUNT, PIN_LED, NEO_GRB + NEO_KHZ800);

namespace ledCtrl {

void begin() {
  strip.begin();
  strip.setBrightness(LED_BRIGHTNESS);
  strip.clear();
  strip.show();
}

void setAction(const String &action) {
  uint8_t r = 0, g = 0, b = 0;
  if (action == "cyan") {
    g = 255;
    b = 255;
  } else if (action == "green") {
    g = 255;
  } else if (action == "blue") {
    b = 255;
  } else {
    // off 或未知动作一律熄灭
  }
  for (uint16_t i = 0; i < strip.numPixels(); i++) {
    strip.setPixelColor(i, strip.Color(r, g, b));
  }
  strip.show();
}

}  // namespace ledCtrl
