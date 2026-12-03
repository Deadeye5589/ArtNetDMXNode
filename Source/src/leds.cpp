#include "leds.h"

#include "pins.h"

static const uint8_t LED_PINS[LED_COUNT] = {PIN_LED_ARTNET_DMXOUT, PIN_LED_DMXIN, PIN_LED_WIFI,
                                            PIN_LED_DIRECTION};
static LedPattern patterns[LED_COUNT] = {LED_OFF, LED_OFF, LED_OFF, LED_OFF};
static bool levels[LED_COUNT] = {false, false, false, false};

static const uint32_t SLOW_PERIOD_MS = 1000;  // 1 Hz
static const uint32_t FAST_PERIOD_MS = 100;   // 10 Hz

void ledsBegin() {
  for (uint8_t i = 0; i < LED_COUNT; i++) {
    pinMode(LED_PINS[i], OUTPUT);
    digitalWrite(LED_PINS[i], LOW);
  }
}

void ledsSet(LedId id, LedPattern p) {
  if (id < LED_COUNT) patterns[id] = p;
}

void ledsUpdate() {
  uint32_t now = millis();
  bool slow = (now % SLOW_PERIOD_MS) < SLOW_PERIOD_MS / 2;
  bool fast = (now % FAST_PERIOD_MS) < FAST_PERIOD_MS / 2;
  for (uint8_t i = 0; i < LED_COUNT; i++) {
    bool on = false;
    switch (patterns[i]) {
      case LED_OFF: on = false; break;
      case LED_ON: on = true; break;
      case LED_SLOW: on = slow; break;
      case LED_FAST: on = fast; break;
    }
    if (on != levels[i]) {
      levels[i] = on;
      digitalWrite(LED_PINS[i], on ? HIGH : LOW);
    }
  }
}

void ledsFlashAll(uint8_t times) {
  for (uint8_t t = 0; t < times; t++) {
    for (uint8_t i = 0; i < LED_COUNT; i++) digitalWrite(LED_PINS[i], HIGH);
    delay(100);
    for (uint8_t i = 0; i < LED_COUNT; i++) digitalWrite(LED_PINS[i], LOW);
    delay(100);
  }
  for (uint8_t i = 0; i < LED_COUNT; i++) levels[i] = false;
}
