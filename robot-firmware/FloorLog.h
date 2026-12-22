// FloorLog - remembers in EEPROM what happened in the last 16 drives and floor
// tests. On the floor there is no USB cable, so this is how to find out
// afterwards how far the robot got, how low its 5V line dropped and why it paused.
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

// Things that are counted during a drive.
enum class DriveEvent : uint8_t {
  TEN_SECONDS,  // drove for another 10 s
  RESTART,      // the Uno restarted, usually because the batteries sagged
  SONAR_LOST,   // stopped because the sonar did not answer
};

// Write the progress and the lowest 5V reading so far. STARTED and DRIVING begin
// a new entry. Takes up to about 25 ms, so call it while the motors are stopped.
void floorLogRecord(FloorProgress progress);

// Call on every pass while the robot drives. Adds up the time driven, also
// across restarts, and counts DriveEvent::TEN_SECONDS.
void floorLogDriving();

// Add one to a counter of the newest entry and store the lowest 5V reading (7 ms).
void floorLogCount(DriveEvent event);

// Note that the running test was cancelled (an `x` on serial).
void floorLogCancelled();

// Print the entries, oldest first.
void floorLogPrint();
