// FloorLog - remembers in EEPROM what happened in the last 16 floor tests.
// On the floor there is no USB cable, so this is how to find out afterwards
// whether the Uno started, how far it got and how low its 5V line dropped. A
// brownout shows up as a test that stops early, followed by a new one.
#pragma once

#include <Arduino.h>

enum class FloorProgress : uint8_t {
  STARTED = 1,     // the program is running, nothing has moved yet
  HEAD_MOVED = 2,  // the head has looked around, about to wait 5 s
  FORWARD = 3,     // about to drive forward
  TURN_LEFT = 4,   // about to turn left
  TURN_RIGHT = 5,  // about to turn right
  FINISHED = 6,
  DRIVING = 7,     // driving by itself (not a floor test)
};

// Write the progress and the lowest 5V reading so far. STARTED begins a new
// entry, and so does DRIVING. Takes up to about 10 ms, so call it while the motors are stopped.
void floorLogRecord(FloorProgress progress);

// Store the lowest 5V reading so far in the newest entry (3 ms).
void floorLogUpdate();

// Note that the running test was cancelled (an `x` on serial).
void floorLogCancelled();

// Measure the 5V line. Call on every pass while the test runs (0.1 ms).
void floorLogSample();

// Print the entries, oldest first.
void floorLogPrint();
