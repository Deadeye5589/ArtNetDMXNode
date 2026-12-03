#pragma once

// ---- RS485 / DMX ----------------------------------------------------------
// Two independent transceivers, DE/RE hard-wired (one receive-only, one
// transmit-only), so DMX in and DMX out run on separate UARTs.
#define PIN_DMX_RX 16  // DMX input  (UART1 RX)
#define PIN_DMX_TX 17  // DMX output (UART2 TX)

// ---- Status LEDs (active-high) --------------------------------------------
#define PIN_LED_ARTNET_DMXOUT 22  // LED1: ArtNet received -> DMX out
#define PIN_LED_DMXIN 19          // LED2: DMX input
#define PIN_LED_WIFI 21           // LED3: WLAN state
#define PIN_LED_DIRECTION 18      // LED4: signal flow direction

// ---- Buttons (active-low, internal pull-up) -------------------------------
#define PIN_BTN_FACTORY_RESET 0  // BOOT button, long press = factory reset
#define PIN_BTN_FORCE_AP 23      // press = open configuration AP

#define FACTORY_RESET_HOLD_MS 5000
