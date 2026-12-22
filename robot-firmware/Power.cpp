#include "Power.h"

#include <avr/wdt.h>

#include "config.h"

namespace {

constexpr uint32_t DRIVING_NOTE = 0x5AFE60D1UL;  // anything else = not driving
constexpr uint8_t SETTLE_MS = 20;                // the internal reference needs a moment

// .noinit: the start-up code does not clear these, so a restart keeps them.
uint32_t note __attribute__((section(".noinit")));
uint16_t lowestMv __attribute__((section(".noinit")));
int16_t ceiling __attribute__((section(".noinit")));  // the limit never rises above this

int16_t limit = 255;
uint16_t currentMv = 0;
uint16_t tickLowestMv = UINT16_MAX;
uint32_t lastTickMs = 0;
uint32_t lastRaiseMs = 0;

// Compare the internal 1.1 V reference with the 5V line. True when there is a
// new value. Never waits: the converter works while the program goes on.
bool measure() {
  if (millis() < SETTLE_MS || (ADCSRA & _BV(ADSC))) return false;
  const uint16_t reading = ADC;
  ADCSRA |= _BV(ADSC);
  if (reading == 0) return false;
  currentMv = static_cast<uint16_t>(1125300UL / reading);  // 1.1 V * 1023 * 1000
  return true;
}

}  // namespace

void powerBegin() {
  MCUSR = 0;
  wdt_enable(WDTO_1S);
  ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);

  if (powerIsDriving()) {
    // The last limit was too high for these batteries: use less from now on.
    ceiling = constrain(ceiling - POWER_RESTART_STEP, POWER_MIN_PWM, 255);
  } else {
    note = 0;
    ceiling = 255;
    lowestMv = UINT16_MAX;
  }
  limit = ceiling;
}

void powerUpdate() {
  wdt_reset();
  if (measure()) {
    lowestMv = min(lowestMv, currentMv);
    tickLowestMv = min(tickLowestMv, currentMv);
  }

  const uint32_t now = millis();
  if (now - lastTickMs < RAMP_TICK_MS) return;
  lastTickMs = now;

  // Down fast, the deeper the dip the faster. Up slowly, so it does not swing.
  if (tickLowestMv < POWER_LOW_MV) {
    const int16_t step = 4 + (POWER_LOW_MV - tickLowestMv) / 20;
    limit = max(limit - step, POWER_MIN_PWM);
    lastRaiseMs = now;
  } else if (limit < ceiling && now - lastRaiseMs >= POWER_RAISE_MS) {
    limit++;
    lastRaiseMs = now;
  }
  tickLowestMv = UINT16_MAX;
}

int16_t powerLimit() { return limit; }

uint16_t powerMv() { return currentMv; }
uint16_t powerLowestMv() { return lowestMv == UINT16_MAX ? 0 : lowestMv; }
void powerForgetLowest() { lowestMv = UINT16_MAX; }

void powerSetDriving(bool isDriving) {
  note = isDriving ? DRIVING_NOTE : 0;
  ceiling = 255;
}

bool powerIsDriving() { return note == DRIVING_NOTE; }
