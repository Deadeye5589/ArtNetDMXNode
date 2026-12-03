#pragma once
#include <Arduino.h>

enum LedPattern : uint8_t { LED_OFF, LED_ON, LED_SLOW, LED_FAST };

enum LedId : uint8_t {
  LED_ARTNET_DMXOUT = 0,  // LED1 GPIO22
  LED_DMXIN = 1,          // LED2 GPIO17
  LED_WIFI = 2,           // LED3 GPIO16
  LED_DIRECTION = 3,      // LED4 GPIO21
  LED_COUNT
};

void ledsBegin();
void ledsSet(LedId id, LedPattern p);
void ledsUpdate();                   // call often from loop()
void ledsFlashAll(uint8_t times);    // blocking, used before reboot
