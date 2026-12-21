// Settings - the values that can be changed while the robot runs.
// Defaults come from config.h. `save` stores the current values in EEPROM.
#pragma once

#include <Arduino.h>

// Every field is an int16_t so that one table can describe them all.
struct Settings {
  int16_t cruiseSpeed, slowSpeed, backSpeed, turnSpeed;  // PWM 0..255
  int16_t slowCm, stopCm, sideCm, edgeCm;
  int16_t backupMs, turnMs, uTurnMs, testMs;
  int16_t invertLeft, invertRight;                       // 0 or 1
  int16_t leftTrim, rightTrim;                           // percent
  int16_t minPwm, rampMs;
  int16_t servoCenterTrim, scanLeftDeg, scanRightDeg;    // degrees
  int16_t servoSettleMs;
  int16_t waveAction;                                    // see WAVE_ACTION in config.h
  int16_t autoFloorTest;                                 // 0 or 1
};

extern Settings settings;

// Where the settings came from at boot (shown in the boot banner).
enum class SettingsSource : uint8_t {
  EEPROM_SAVED,    // loaded from EEPROM
  NOTHING_SAVED,   // config.h, because EEPROM is empty or damaged
  CONFIG_CHANGED,  // config.h, because it was edited after the last save
};

enum class SetResult : uint8_t { OK, UNKNOWN_NAME, OUT_OF_RANGE };

SettingsSource loadSettings();

// Takes up to about 150 ms (EEPROM is slow), so only call it when stopped.
void saveSettings();

SetResult setSetting(const char* name, long value);

// Print one setting as "name = value  (min..max)"; index 0..settingsCount()-1.
uint8_t settingsCount();
void printSetting(uint8_t index);
void printSetting(const char* name);
