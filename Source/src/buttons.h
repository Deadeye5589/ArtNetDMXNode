#pragma once
#include <Arduino.h>

enum ButtonEvent : uint8_t {
  BTN_NONE = 0,
  BTN_FACTORY_RESET,  // GPIO0 held for FACTORY_RESET_HOLD_MS
  BTN_FORCE_AP,       // GPIO23 pressed
};

void buttonsBegin();
ButtonEvent buttonsPoll();  // call often from loop()
