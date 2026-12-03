#pragma once
#include <Arduino.h>

#define ARTNET_PORT 6454

struct ArtnetStats {
  uint32_t rxDmx = 0;          // ArtDmx accepted for our input universe
  uint32_t rxErrors = 0;       // malformed / out-of-order packets
  uint32_t rxPolls = 0;
  uint32_t txDmx = 0;          // ArtDmx sent (DMX in -> ArtNet)
  uint32_t lastRxValidMs = 0;  // 0 = never
  uint32_t lastRxErrorMs = 0;  // 0 = never
};

extern ArtnetStats artnetStats;

void artnetBegin();
void artnetLoop();  // receive + send, call often from loop()
