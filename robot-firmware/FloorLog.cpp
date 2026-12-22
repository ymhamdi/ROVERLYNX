#include "FloorLog.h"

#include <EEPROM.h>

#include "Power.h"

namespace {

// Well after the settings, which start at address 0 (checked in Settings.cpp).
constexpr int NEWEST_ADDRESS = 400;   // number of the newest entry
constexpr int ENTRIES_ADDRESS = 401;
constexpr uint8_t ENTRY_COUNT = 16;

// The bytes of one entry: progress, lowest 5V, then one counter per DriveEvent.
constexpr uint8_t LOWEST = 1;
constexpr uint8_t COUNTERS = 2;
constexpr uint8_t COUNTER_COUNT = 3;
constexpr uint8_t ENTRY_SIZE = COUNTERS + COUNTER_COUNT;

constexpr uint8_t CANCELLED_FLAG = 0x80;  // added to the progress byte
constexpr uint8_t MV_PER_UNIT = 25;       // the 5V reading is stored in 25 mV steps
constexpr uint8_t NOT_MEASURED = 255;
constexpr uint16_t TEN_SECONDS_MS = 10000;

// Time driven but not counted yet. In .noinit, so a restart does not lose it.
uint16_t uncountedMs __attribute__((section(".noinit")));
uint32_t lastDrivingMs = 0;

uint8_t newestEntry() {
  const uint8_t index = EEPROM.read(NEWEST_ADDRESS);
  return index < ENTRY_COUNT ? index : ENTRY_COUNT - 1;  // blank EEPROM reads 255
}

int addressOf(uint8_t entry) { return ENTRIES_ADDRESS + ENTRY_SIZE * entry; }

int counterAddress(uint8_t entry, DriveEvent event) {
  return addressOf(entry) + COUNTERS + static_cast<uint8_t>(event);
}

void storeLowest() {
  const uint16_t mv = powerLowestMv();
  EEPROM.update(addressOf(newestEntry()) + LOWEST,
                mv == 0 ? NOT_MEASURED : static_cast<uint8_t>(min(mv / MV_PER_UNIT, 254)));
}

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
    for (uint8_t i = 0; i < COUNTER_COUNT; i++) EEPROM.update(addressOf(entry) + COUNTERS + i, 0);
    powerForgetLowest();
    uncountedMs = 0;
    lastDrivingMs = millis();
  }
  EEPROM.update(addressOf(entry), static_cast<uint8_t>(progress));
  storeLowest();
}

void floorLogDriving() {
  const uint32_t now = millis();
  // After a restart millis() starts again at 0, and the first pass adds the
  // time since then. The limit only guards against a stale lastDrivingMs.
  uncountedMs += static_cast<uint16_t>(min(now - lastDrivingMs, 1000UL));
  lastDrivingMs = now;
  if (uncountedMs >= TEN_SECONDS_MS) {
    uncountedMs -= TEN_SECONDS_MS;
    floorLogCount(DriveEvent::TEN_SECONDS);
  }
}

void floorLogCount(DriveEvent event) {
  const int address = counterAddress(newestEntry(), event);
  const uint8_t count = EEPROM.read(address);
  if (count < 255) EEPROM.update(address, count + 1);
  storeLowest();
}

void floorLogCancelled() {
  const int address = addressOf(newestEntry());
  EEPROM.update(address, EEPROM.read(address) | CANCELLED_FLAG);
}

void floorLogPrint() {
  Serial.println(F("Last drives and floor tests, oldest first:"));
  bool any = false;
  for (uint8_t i = 1; i <= ENTRY_COUNT; i++) {
    const uint8_t entry = (newestEntry() + i) % ENTRY_COUNT;
    const int address = addressOf(entry);
    const uint8_t progress = EEPROM.read(address);
    const uint8_t lowest = EEPROM.read(address + LOWEST);
    if (progress == 255) continue;
    const __FlashStringHelper* text = describe(progress & ~CANCELLED_FLAG);
    if (text == nullptr) continue;
    any = true;
    Serial.print(text);
    if (progress == static_cast<uint8_t>(FloorProgress::DRIVING)) {
      Serial.print(F(" for "));
      Serial.print(EEPROM.read(counterAddress(entry, DriveEvent::TEN_SECONDS)) * 10);
      Serial.print(F(" s or a bit more, restarts "));
      Serial.print(EEPROM.read(counterAddress(entry, DriveEvent::RESTART)));
      Serial.print(F(", sonar lost "));
      Serial.print(EEPROM.read(counterAddress(entry, DriveEvent::SONAR_LOST)));
    }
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
