#include "dmx_io.h"

#include <esp_dmx.h>

#include "pins.h"

DmxStats dmxStats;

static const dmx_port_t DMX_PORT_IN = DMX_NUM_1;
static const dmx_port_t DMX_PORT_OUT = DMX_NUM_2;
static const uint32_t DMX_OUT_PERIOD_MS = 25;      // ~40 Hz refresh
static const uint32_t ARTNET_HOLD_INDICATE_MS = 1000;

static portMUX_TYPE outMux = portMUX_INITIALIZER_UNLOCKED;
static portMUX_TYPE inMux = portMUX_INITIALIZER_UNLOCKED;

// ---- output side (written by ArtNet in loop(), read by TX task) ----------
static uint8_t outUniverse[DMX_UNIVERSE_SIZE];
static bool outHaveData = false;
static uint32_t outLastUpdateMs = 0;
static volatile DmxOutState outState = DMXOUT_DISABLED;

// ---- input side (written by RX task, read by loop()) ---------------------
static uint8_t inUniverse[DMX_UNIVERSE_SIZE];
static uint32_t inFrameNo = 0;

static bool installPort(dmx_port_t port, int tx, int rx) {
  dmx_config_t cfg = DMX_CONFIG_DEFAULT;
  dmx_personality_t personalities[] = {{1, "Default"}};
  if (!dmx_driver_install(port, &cfg, personalities, 1)) {
    Serial.printf("[dmx] driver install failed on port %d\n", port);
    return false;
  }
  if (!dmx_set_pin(port, tx, rx, DMX_PIN_NO_CHANGE)) {
    Serial.printf("[dmx] set_pin failed on port %d\n", port);
    return false;
  }
  return true;
}

static void dmxTxTask(void *) {
  static uint8_t frame[DMX_PACKET_SIZE];  // slot 0 = start code
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(DMX_OUT_PERIOD_MS));

    bool haveData;
    uint32_t lastUpdate;
    portENTER_CRITICAL(&outMux);
    memcpy(frame + 1, outUniverse, DMX_UNIVERSE_SIZE);
    haveData = outHaveData;
    lastUpdate = outLastUpdateMs;
    portEXIT_CRITICAL(&outMux);

    uint32_t age = millis() - lastUpdate;
    bool timedOut = !haveData || age > config.lossTimeoutMs;
    bool send = true;
    DmxOutState state;

    if (!haveData) {
      state = DMXOUT_WAITING;
    } else if (age <= ARTNET_HOLD_INDICATE_MS) {
      state = DMXOUT_ACTIVE;
    } else {
      state = DMXOUT_HOLD;
    }

    switch (config.lossMode) {
      case LOSS_HOLD:
        break;  // keep sending the last frame (zeros until first ArtNet)
      case LOSS_HOLD_BLACKOUT:
        if (timedOut) {
          memset(frame + 1, 0, DMX_UNIVERSE_SIZE);
          if (haveData) state = DMXOUT_BLACKOUT;
        }
        break;
      case LOSS_STOP:
        if (timedOut) {
          send = false;
          if (haveData) state = DMXOUT_STOPPED;
        }
        break;
    }
    outState = state;

    if (send) {
      frame[0] = 0x00;  // DMX512 start code
      dmx_write(DMX_PORT_OUT, frame, DMX_PACKET_SIZE);
      dmx_send(DMX_PORT_OUT);
      dmx_wait_sent(DMX_PORT_OUT, pdMS_TO_TICKS(DMX_OUT_PERIOD_MS + 10));
      dmxStats.txFrames++;
    }
  }
}

static void dmxRxTask(void *) {
  static uint8_t frame[DMX_PACKET_SIZE];
  for (;;) {
    dmx_packet_t pkt;
    size_t size = dmx_receive(DMX_PORT_IN, &pkt, DMX_TIMEOUT_TICK);
    if (size > 0 && pkt.err == DMX_OK) {
      if (pkt.sc != 0x00 || pkt.is_rdm) continue;  // ignore alternate start codes / RDM
      memset(frame, 0, sizeof(frame));
      dmx_read(DMX_PORT_IN, frame, size);
      portENTER_CRITICAL(&inMux);
      memcpy(inUniverse, frame + 1, DMX_UNIVERSE_SIZE);
      inFrameNo++;
      portEXIT_CRITICAL(&inMux);
      dmxStats.rxFrames++;
      dmxStats.lastRxValidMs = millis();
    } else if (pkt.err != DMX_ERR_TIMEOUT) {
      dmxStats.rxErrors++;
      dmxStats.lastRxErrorMs = millis();
    }
  }
}

void dmxBegin() {
  memset(outUniverse, 0, sizeof(outUniverse));
  memset(inUniverse, 0, sizeof(inUniverse));

  if (modeHasDmxOut(config.mode)) {
    outState = DMXOUT_WAITING;
    if (installPort(DMX_PORT_OUT, PIN_DMX_TX, DMX_PIN_NO_CHANGE)) {
      xTaskCreatePinnedToCore(dmxTxTask, "dmxTx", 4096, nullptr, 3, nullptr, 1);
      Serial.printf("[dmx] output on GPIO%d\n", PIN_DMX_TX);
    }
  }
  if (modeHasDmxIn(config.mode)) {
    if (installPort(DMX_PORT_IN, DMX_PIN_NO_CHANGE, PIN_DMX_RX)) {
      xTaskCreatePinnedToCore(dmxRxTask, "dmxRx", 4096, nullptr, 3, nullptr, 1);
      Serial.printf("[dmx] input on GPIO%d\n", PIN_DMX_RX);
    }
  }
}

void dmxOutSetUniverse(const uint8_t *data, uint16_t len) {
  if (len > DMX_UNIVERSE_SIZE) len = DMX_UNIVERSE_SIZE;
  portENTER_CRITICAL(&outMux);
  memcpy(outUniverse, data, len);
  if (len < DMX_UNIVERSE_SIZE) memset(outUniverse + len, 0, DMX_UNIVERSE_SIZE - len);
  outHaveData = true;
  outLastUpdateMs = millis();
  portEXIT_CRITICAL(&outMux);
}

DmxOutState dmxOutState() { return outState; }

const char *dmxOutStateName(DmxOutState s) {
  switch (s) {
    case DMXOUT_DISABLED: return "disabled";
    case DMXOUT_WAITING: return "waiting for ArtNet";
    case DMXOUT_ACTIVE: return "active";
    case DMXOUT_HOLD: return "holding last frame";
    case DMXOUT_BLACKOUT: return "blackout";
    case DMXOUT_STOPPED: return "stopped";
  }
  return "?";
}

bool dmxInGetFrame(uint8_t *out, uint32_t *frameNo) {
  bool fresh = false;
  portENTER_CRITICAL(&inMux);
  if (inFrameNo != *frameNo) {
    memcpy(out, inUniverse, DMX_UNIVERSE_SIZE);
    *frameNo = inFrameNo;
    fresh = true;
  }
  portEXIT_CRITICAL(&inMux);
  return fresh;
}
