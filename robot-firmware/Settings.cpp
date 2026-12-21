#include "Settings.h"

#include <EEPROM.h>
#include <stddef.h>
#include <util/crc16.h>

#include "config.h"

Settings settings;

namespace {

// One row per setting: its serial name, where it lives in the struct, its
// default from config.h and its allowed range. Kept in flash.
struct Param {
  char name[8];
  uint8_t offset;
  int16_t defaultValue;
  int16_t minValue;
  int16_t maxValue;
};

#define FIELD(member) static_cast<uint8_t>(offsetof(Settings, member))

const Param PARAMS[] PROGMEM = {
    {"cruise",  FIELD(cruiseSpeed),     CRUISE_SPEED,      0,    255},
    {"slow",    FIELD(slowSpeed),       SLOW_SPEED,        0,    255},
    {"back",    FIELD(backSpeed),       BACK_SPEED,        0,    255},
    {"turn",    FIELD(turnSpeed),       TURN_SPEED,        0,    255},
    {"slowcm",  FIELD(slowCm),          SLOW_CM,           5,    300},
    {"stopcm",  FIELD(stopCm),          STOP_CM,           5,    200},
    {"sidecm",  FIELD(sideCm),          SIDE_CM,           5,    200},
    {"edgecm",  FIELD(edgeCm),          EDGE_CM,           0,    200},
    {"backms",  FIELD(backupMs),        BACKUP_MS,         0,    3000},
    {"turnms",  FIELD(turnMs),          TURN_MS,           50,   5000},
    {"uturnms", FIELD(uTurnMs),         U_TURN_MS,         50,   8000},
    {"testms",  FIELD(testMs),          TEST_MS,           100,  5000},
    {"invl",    FIELD(invertLeft),      INVERT_LEFT,       0,    1},
    {"invr",    FIELD(invertRight),     INVERT_RIGHT,      0,    1},
    {"ltrim",   FIELD(leftTrim),        LEFT_TRIM,         -40,  40},
    {"rtrim",   FIELD(rightTrim),       RIGHT_TRIM,        -40,  40},
    {"minpwm",  FIELD(minPwm),          MIN_PWM,           0,    200},
    {"rampms",  FIELD(rampMs),          RAMP_MS,           50,   2000},
    {"center",  FIELD(servoCenterTrim), SERVO_CENTER_TRIM, -45,  45},
    {"ldeg",    FIELD(scanLeftDeg),     SCAN_LEFT_DEG,     -90,  90},
    {"rdeg",    FIELD(scanRightDeg),    SCAN_RIGHT_DEG,    -90,  90},
    {"settle",  FIELD(servoSettleMs),   SERVO_SETTLE_MS,   100,  2000},
    {"wave",    FIELD(waveAction),      WAVE_ACTION,       0,    4},
    {"auto",    FIELD(autoFloorTest),   AUTO_FLOOR_TEST,   0,    1},
};

#undef FIELD

constexpr uint8_t PARAM_COUNT = sizeof(PARAMS) / sizeof(PARAMS[0]);
static_assert(sizeof(Settings) == PARAM_COUNT * sizeof(int16_t),
              "every field of Settings needs exactly one row in PARAMS");

Param readParam(uint8_t index) {
  Param p;
  memcpy_P(&p, &PARAMS[index], sizeof(p));
  return p;
}

int16_t& valueOf(const Param& p) {
  return *reinterpret_cast<int16_t*>(reinterpret_cast<uint8_t*>(&settings) + p.offset);
}

// Index of the setting called `name`, or PARAM_COUNT if there is none.
uint8_t findParam(const char* name) {
  for (uint8_t i = 0; i < PARAM_COUNT; i++) {
    if (strcmp(name, readParam(i).name) == 0) return i;
  }
  return PARAM_COUNT;
}

// What is stored at EEPROM address 0.
struct SavedBlock {
  Settings values;
  uint16_t defaultsCrc;  // checksum of the config.h defaults at the time of saving
  uint16_t crc;          // checksum of everything above
};
static_assert(sizeof(SavedBlock) <= 300, "the settings would overwrite FloorLog in EEPROM");

uint16_t crcOf(const void* data, size_t size) {
  const uint8_t* bytes = static_cast<const uint8_t*>(data);
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < size; i++) crc = _crc16_update(crc, bytes[i]);
  return crc;
}

void applyDefaults() {
  for (uint8_t i = 0; i < PARAM_COUNT; i++) {
    const Param p = readParam(i);
    valueOf(p) = p.defaultValue;
  }
}

uint16_t crcOfDefaults() {
  uint16_t crc = 0xFFFF;
  for (uint8_t i = 0; i < PARAM_COUNT; i++) {
    const int16_t value = readParam(i).defaultValue;
    crc = _crc16_update(crc, lowByte(value));
    crc = _crc16_update(crc, highByte(value));
  }
  return crc;
}

}  // namespace

SettingsSource loadSettings() {
  applyDefaults();

  SavedBlock block;
  EEPROM.get(0, block);
  if (block.crc != crcOf(&block, offsetof(SavedBlock, crc))) {
    return SettingsSource::NOTHING_SAVED;
  }
  // Without this check, editing config.h and uploading would silently change
  // nothing, because the older EEPROM values would overwrite the edit.
  if (block.defaultsCrc != crcOfDefaults()) {
    return SettingsSource::CONFIG_CHANGED;
  }
  settings = block.values;
  return SettingsSource::EEPROM_SAVED;
}

void saveSettings() {
  SavedBlock block;
  block.values = settings;
  block.defaultsCrc = crcOfDefaults();
  block.crc = crcOf(&block, offsetof(SavedBlock, crc));
  EEPROM.put(0, block);  // only writes the bytes that changed
}

SetResult setSetting(const char* name, long value) {
  const uint8_t index = findParam(name);
  if (index == PARAM_COUNT) return SetResult::UNKNOWN_NAME;
  const Param p = readParam(index);
  if (value < p.minValue || value > p.maxValue) return SetResult::OUT_OF_RANGE;
  valueOf(p) = static_cast<int16_t>(value);
  return SetResult::OK;
}

uint8_t settingsCount() { return PARAM_COUNT; }

void printSetting(uint8_t index) {
  if (index >= PARAM_COUNT) return;
  const Param p = readParam(index);
  Serial.print(p.name);
  Serial.print(F(" = "));
  Serial.print(valueOf(p));
  Serial.print(F("  ("));
  Serial.print(p.minValue);
  Serial.print(F(".."));
  Serial.print(p.maxValue);
  Serial.println(')');
}

void printSetting(const char* name) { printSetting(findParam(name)); }
