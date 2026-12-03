// ArtNet <-> DMX node for ESP32
//
// Modules:
//   config        settings in NVS (Preferences), reloaded at boot
//   wifi_manager  STA connect, WLED-style fallback AP, captive DNS, mDNS
//   artnet        ArtDmx in/out, ArtPoll/ArtPollReply on UDP 6454
//   dmx_io        esp_dmx RX (GPIO18) / TX (GPIO19) tasks, signal-loss handling
//   web_ui        status page, settings, OTA update
//   leds/buttons  status LEDs, factory reset (GPIO0) and force-AP (GPIO23)

#include <Arduino.h>

#include "artnet.h"
#include "buttons.h"
#include "config.h"
#include "dmx_io.h"
#include "leds.h"
#include "pins.h"
#include "web_ui.h"
#include "wifi_manager.h"

static const uint32_t ACTIVITY_WINDOW_MS = 1000;

static bool recent(uint32_t ts, uint32_t now) { return ts != 0 && now - ts < ACTIVITY_WINDOW_MS; }

static void updateLeds() {
  uint32_t now = millis();

  // LED1: ArtNet -> DMX out. Fast = valid ArtNet, slow = only bad ArtNet, off = none.
  LedPattern p1 = LED_OFF;
  if (modeHasDmxOut(config.mode)) {
    if (recent(artnetStats.lastRxValidMs, now)) p1 = LED_FAST;
    else if (recent(artnetStats.lastRxErrorMs, now)) p1 = LED_SLOW;
  }
  ledsSet(LED_ARTNET_DMXOUT, p1);

  // LED2: DMX in. Fast = valid DMX, slow = only bad DMX, off = none.
  LedPattern p2 = LED_OFF;
  if (modeHasDmxIn(config.mode)) {
    if (recent(dmxStats.lastRxValidMs, now)) p2 = LED_FAST;
    else if (recent(dmxStats.lastRxErrorMs, now)) p2 = LED_SLOW;
  }
  ledsSet(LED_DMXIN, p2);

  // LED3: WLAN. Solid = connected, slow = AP, fast = connecting.
  switch (wifiLedState()) {
    case WIFI_STATE_CONNECTED: ledsSet(LED_WIFI, LED_ON); break;
    case WIFI_STATE_AP: ledsSet(LED_WIFI, LED_SLOW); break;
    case WIFI_STATE_CONNECTING: ledsSet(LED_WIFI, LED_FAST); break;
  }

  // LED4: direction. Slow = ArtNet->DMX, fast = DMX->ArtNet, solid = both.
  switch (config.mode) {
    case MODE_ARTNET_TO_DMX: ledsSet(LED_DIRECTION, LED_SLOW); break;
    case MODE_DMX_TO_ARTNET: ledsSet(LED_DIRECTION, LED_FAST); break;
    case MODE_BIDIRECTIONAL: ledsSet(LED_DIRECTION, LED_ON); break;
  }

  ledsUpdate();
}

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.printf("\n[sys] ArtNet DMX Node %s\n", FW_VERSION);

  ledsBegin();
  buttonsBegin();
  configLoad();
  Serial.printf("[sys] mode: %s\n", modeName(config.mode));

  dmxBegin();
  wifiBegin();
  artnetBegin();
  webBegin();
}

void loop() {
  switch (buttonsPoll()) {
    case BTN_FACTORY_RESET:
      Serial.println("[sys] factory reset by button");
      configFactoryReset();
      ledsFlashAll(10);
      ESP.restart();
      break;
    case BTN_FORCE_AP:
      wifiForceAp();
      break;
    case BTN_NONE:
      break;
  }

  wifiLoop();
  artnetLoop();
  webLoop();
  updateLeds();
  delay(1);  // yield to idle task / watchdog
}
