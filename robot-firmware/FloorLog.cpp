#include "FloorLog.h"

#include <EEPROM.h>

namespace {

// Well after the settings, which start at address 0 (checked in Settings.cpp).
constexpr int NEWEST_ADDRESS = 300;   // number of the newest entry
constexpr int ENTRIES_ADDRESS = 301;  // two bytes per entry: progress, lowest 5V
constexpr uint8_t ENTRY_COUNT = 16;

constexpr uint8_t CANCELLED_FLAG = 0x80;  // added to the progress byte
constexpr uint8_t MV_PER_UNIT = 25;       // the 5V reading is stored in 25 mV steps
constexpr uint8_t NOT_MEASURED = 255;
constexpr uint8_t SETTLE_MS = 20;         // the internal reference needs a moment

uint16_t lowestMv = UINT16_MAX;
uint32_t sampleFromMs = 0;

uint8_t newestEntry() {
  const uint8_t index = EEPROM.read(NEWEST_ADDRESS);
  return index < ENTRY_COUNT ? index : ENTRY_COUNT - 1;  // blank EEPROM reads 255
}

int addressOf(uint8_t entry) { return ENTRIES_ADDRESS + 2 * entry; }

const __FlashStringHelper* describe(uint8_t progress) {
  switch (static_cast<FloorProgress>(progress)) {
    case FloorProgress::STARTED:    return F("- started, head not moved yet");
    case FloorProgress::HEAD_MOVED: return F("- head moved, not driven yet");
    case FloorProgress::FORWARD:    return F("- got to: drive forward");
    case FloorProgress::TURN_LEFT:  return F("- got to: turn left");
    case FloorProgress::TURN_RIGHT: return F("- got to: turn right");
    case FloorProgress::FINISHED:   return F("- finished");
    case FloorProgress::DRIVING:    return F("- drove by itself");
  }
  return nullptr;  // never used
}

}  // namespace

void floorLogRecord(FloorProgress progress) {
  uint8_t entry = newestEntry();
  if (progress == FloorProgress::STARTED || progress == FloorProgress::DRIVING) {
    entry = (entry + 1) % ENTRY_COUNT;
    EEPROM.update(NEWEST_ADDRESS, entry);
    lowestMv = UINT16_MAX;
    // Measure the internal 1.1 V reference against the 5V line.
    ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
    sampleFromMs = millis() + SETTLE_MS;
  }
  EEPROM.update(addressOf(entry), static_cast<uint8_t>(progress));
  floorLogUpdate();
}

void floorLogUpdate() {
  EEPROM.update(addressOf(newestEntry()) + 1,
                lowestMv == UINT16_MAX ? NOT_MEASURED
                                       : static_cast<uint8_t>(min(lowestMv / MV_PER_UNIT, 254)));
}

void floorLogCancelled() {
  const int address = addressOf(newestEntry());
  EEPROM.update(address, EEPROM.read(address) | CANCELLED_FLAG);
}

void floorLogSample() {
  if (static_cast<int32_t>(millis() - sampleFromMs) < 0) return;
  ADCSRA |= _BV(ADSC);
  while (ADCSRA & _BV(ADSC)) {}  // about 0.1 ms
  const uint16_t reading = ADC;
  if (reading == 0) return;
  // 1.1 V * 1023 * 1000. The reference itself is only exact to about 10%.
  const uint16_t mv = static_cast<uint16_t>(1125300UL / reading);
  if (mv < lowestMv) lowestMv = mv;
}

void floorLogPrint() {
  Serial.println(F("Floor tests, oldest first:"));
  bool any = false;
  for (uint8_t i = 1; i <= ENTRY_COUNT; i++) {
    const int address = addressOf((newestEntry() + i) % ENTRY_COUNT);
    const uint8_t progress = EEPROM.read(address);
    const uint8_t lowest = EEPROM.read(address + 1);
    if (progress == 255) continue;
    const __FlashStringHelper* text = describe(progress & ~CANCELLED_FLAG);
    if (text == nullptr) continue;
    any = true;
    Serial.print(text);
    if (progress & CANCELLED_FLAG) Serial.print(F(", cancelled by x"));
    if (lowest != NOT_MEASURED) {
      Serial.print(F(", lowest 5V line "));
      Serial.print(lowest * MV_PER_UNIT / 1000.0, 2);
      Serial.print(F(" V"));
    }
    Serial.println();
  }
  if (!any) Serial.println(F("- none yet"));
}
