// Sonar - HC-SR04 distance sensor with a median filter.
#pragma once

#include <Arduino.h>

#include "config.h"

class Sonar {
 public:
  void begin();

  // Forget old readings. Call whenever the sonar starts looking somewhere else.
  void clear();

  // Ping if at least SONAR_INTERVAL_MS has passed. Returns true when there is
  // a new reading. Blocks for the echo only, SONAR_TIMEOUT_US at most.
  bool update();

  // Number of readings since clear(), up to SONAR_HISTORY.
  uint8_t count() const { return count_; }

  // Latest single reading in cm. SONAR_FAR_CM means nothing in range.
  int16_t last() const;

  // Median of the latest n readings. Needs count() >= n.
  int16_t median(uint8_t n) const;

  // Smallest of the latest n readings. Needs count() >= n.
  int16_t closest(uint8_t n) const;

  // True if the sensor has stopped working: Echo never goes HIGH (loose or
  // missing wire) or is stuck HIGH. Not the same as "nothing in range".
  bool isSilent() const { return misses_ >= SONAR_MAX_MISSES; }

 private:
  int16_t newest(uint8_t age) const;  // age 0 = latest reading

  int16_t history_[SONAR_HISTORY];
  uint8_t next_ = 0;
  uint8_t count_ = 0;
  uint8_t misses_ = 0;
  uint32_t lastPingMs_ = 0;
};
