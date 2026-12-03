#pragma once
#include <Arduino.h>

#include "config.h"

#define DMX_UNIVERSE_SIZE 512

enum DmxOutState : uint8_t {
  DMXOUT_DISABLED = 0,  // mode without DMX output
  DMXOUT_WAITING,       // no ArtNet received yet
  DMXOUT_ACTIVE,        // ArtNet arriving, sending live data
  DMXOUT_HOLD,          // ArtNet missing, holding last frame
  DMXOUT_BLACKOUT,      // ArtNet lost, sending zeros
  DMXOUT_STOPPED,       // ArtNet lost, output stopped
};

struct DmxStats {
  volatile uint32_t txFrames = 0;
  volatile uint32_t rxFrames = 0;
  volatile uint32_t rxErrors = 0;
  volatile uint32_t lastRxValidMs = 0;  // 0 = never
  volatile uint32_t lastRxErrorMs = 0;  // 0 = never
};

extern DmxStats dmxStats;

void dmxBegin();

// ArtNet -> DMX out: store a new universe (len <= 512, missing slots = 0).
void dmxOutSetUniverse(const uint8_t *data, uint16_t len);
DmxOutState dmxOutState();
const char *dmxOutStateName(DmxOutState s);

// DMX in -> ArtNet: copies the latest valid frame (512 bytes) into `out`
// if its frame number differs from *frameNo. Returns true on a new frame.
bool dmxInGetFrame(uint8_t *out, uint32_t *frameNo);
