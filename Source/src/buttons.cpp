#include "buttons.h"

#include "pins.h"

static const uint32_t DEBOUNCE_MS = 50;

struct Btn {
  uint8_t pin;
  bool stable;          // debounced state, true = pressed
  bool raw;
  uint32_t rawChangedMs;
  uint32_t pressedSinceMs;
  bool fired;           // event already emitted for this press
};

static Btn resetBtn = {PIN_BTN_FACTORY_RESET, false, false, 0, 0, false};
static Btn apBtn = {PIN_BTN_FORCE_AP, false, false, 0, 0, false};

static void debounce(Btn &b, uint32_t now) {
  bool raw = digitalRead(b.pin) == LOW;  // active-low
  if (raw != b.raw) {
    b.raw = raw;
    b.rawChangedMs = now;
  }
  if (b.raw != b.stable && now - b.rawChangedMs >= DEBOUNCE_MS) {
    b.stable = b.raw;
    if (b.stable) {
      b.pressedSinceMs = now;
      b.fired = false;
    }
  }
}

void buttonsBegin() {
  pinMode(PIN_BTN_FACTORY_RESET, INPUT_PULLUP);
  pinMode(PIN_BTN_FORCE_AP, INPUT_PULLUP);
  // Ignore a button that is already held during boot until it is released once.
  uint32_t now = millis();
  resetBtn.raw = resetBtn.stable = digitalRead(PIN_BTN_FACTORY_RESET) == LOW;
  resetBtn.fired = resetBtn.stable;
  resetBtn.pressedSinceMs = now;
  apBtn.raw = apBtn.stable = digitalRead(PIN_BTN_FORCE_AP) == LOW;
  apBtn.fired = false;  // AP button held at boot -> open AP right away
  apBtn.pressedSinceMs = now;
}

ButtonEvent buttonsPoll() {
  uint32_t now = millis();
  debounce(resetBtn, now);
  debounce(apBtn, now);

  if (resetBtn.stable && !resetBtn.fired && now - resetBtn.pressedSinceMs >= FACTORY_RESET_HOLD_MS) {
    resetBtn.fired = true;
    return BTN_FACTORY_RESET;
  }
  if (apBtn.stable && !apBtn.fired) {
    apBtn.fired = true;
    return BTN_FORCE_AP;
  }
  return BTN_NONE;
}
