// Power - watches the 5V line and keeps a drive going when the batteries sag.
//
// Motors that speed up or push against something pull the battery voltage down,
// and below about 2.7 V the Uno restarts. So the motors get less power as soon
// as the 5V line drops, and a note in RAM says whether the robot was driving.
// That note survives a restart, but not switching the battery off.
#pragma once

#include <Arduino.h>

// Call early in setup(). Also starts the watchdog, which restarts the Uno if
// the program ever hangs.
void powerBegin();

// Call on every pass of loop().
void powerUpdate();

// The highest PWM value the motors may use right now.
int16_t powerLimit();

// The 5V line in millivolts, exact to about 10%: now, and the lowest value since
// powerForgetLowest(). 0 = not measured yet.
uint16_t powerMv();
uint16_t powerLowestMv();
void powerForgetLowest();

// The note. After a restart in the middle of a drive it is still true.
void powerSetDriving(bool isDriving);
bool powerIsDriving();
