// config.h - every pin and every setting in one place.
//
// Values marked "(set: name)" can also be changed while the robot runs with
// the serial command `set <name> <value>`, and kept with `save`.
// If you edit one of those defaults here and upload, the new config.h value
// wins: values saved in EEPROM before the edit are ignored.
#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------- Pins ------
// Wired through an Arduino Sensor Shield v5.0, as measured on the robot. ENB
// must stay on D3: Servo.h takes Timer1, which kills PWM on D9/D10. ENA sits on
// D7, which has no PWM hardware, so Motors.cpp makes its PWM with Timer2.
constexpr uint8_t PIN_LEFT_PWM  = 7;   // L298N ENA
constexpr uint8_t PIN_LEFT_IN1  = 6;   // L298N IN1
constexpr uint8_t PIN_LEFT_IN2  = 5;   // L298N IN2
constexpr uint8_t PIN_RIGHT_PWM = 3;   // L298N ENB
constexpr uint8_t PIN_RIGHT_IN3 = 4;   // L298N IN3
constexpr uint8_t PIN_RIGHT_IN4 = 2;   // L298N IN4
constexpr uint8_t PIN_SERVO     = 11;  // SG90 signal
constexpr uint8_t PIN_TRIG      = 13;  // HC-SR04 Trig. Also the L light, so never use LED_BUILTIN
constexpr uint8_t PIN_ECHO      = 12;  // HC-SR04 Echo

// -------------------------------------------------------------- Speeds ------
// PWM values, 0..255.
constexpr int16_t CRUISE_SPEED = 190;  // (set: cruise) free road
constexpr int16_t SLOW_SPEED   = 145;  // (set: slow)   at STOP_CM; in between the speed changes gradually
constexpr int16_t BACK_SPEED   = 180;  // (set: back)   backing up
constexpr int16_t TURN_SPEED   = 210;  // (set: turn)   outer wheel in a tight turn, rises to 255 if it takes long

// ----------------------------------------------------------- Distances ------
constexpr int16_t SLOW_CM = 75;        // (set: slowcm) start slowing down and curving away below this
constexpr int16_t STOP_CM = 30;        // (set: stopcm) tight turn below this
constexpr int16_t SIDE_CM = 35;        // (set: sidecm) steer away from a side closer than this; both = dead end
constexpr int16_t EDGE_CM = 18;        // (set: edgecm) a side this close: steer away as hard as possible
constexpr int16_t HALF_SIDE_CM = 60;   // the same for the looks half way to the side: start steering
constexpr int16_t HALF_EDGE_CM = 28;   // ...and steer as hard as possible
constexpr int16_t CLEAR_CM = 50;       // a turn goes on until the road ahead is free for this far
constexpr int16_t TOO_CLOSE_CM = 8;    // no room to turn: back up first

// -------------------------------------------------------------- Timing ------
constexpr int16_t BACKUP_MS = 400;     // (set: backms)  how long to back up
constexpr int16_t TURN_MS   = 450;     // (set: turnms)  rl, rr and the floor test, about 90 degrees
constexpr int16_t U_TURN_MS = 900;     // (set: uturnms) ru; also the shortest turn out of a dead end
constexpr int16_t TEST_MS   = 1000;    // (set: testms)  length of tl / tr / tb
constexpr uint16_t BRAKE_MS = 150;     // pause between braking and reversing
constexpr uint16_t SHORTEST_TURN_MS = 200;  // driving: a turn takes at least this long...
constexpr uint16_t LONGEST_TURN_MS = 4000;  // ...and after this long there is no way out here
constexpr uint16_t SAME_TURN_MS = 1500;  // blocked again this soon after a turn: keep turning the same way
constexpr uint16_t PASSING_MS = 800;     // after a near side reading: still beside it, do not steer back into it
constexpr uint16_t STUCK_MS = 2500;      // driving this long without getting closer or further: stuck
constexpr int16_t STUCK_CM = 3;          // ...change in distance that counts as moving

// -------------------------------------------------------------- Motors ------
constexpr int16_t INVERT_LEFT  = 0;    // (set: invl) 1 if the left wheel runs backwards
constexpr int16_t INVERT_RIGHT = 0;    // (set: invr) 1 if the right wheel runs backwards
constexpr int16_t LEFT_TRIM    = 0;    // (set: ltrim) percent, -5 = left side 5% slower
constexpr int16_t RIGHT_TRIM   = 0;    // (set: rtrim) percent, -5 = right side 5% slower
constexpr int16_t MIN_PWM      = 100;  // (set: minpwm) TT motors stall below about 80-100
constexpr int16_t RAMP_MS      = 400;  // (set: rampms) time to ramp from 0 to 255
constexpr uint8_t RAMP_TICK_MS = 10;   // how often the ramp takes a step

// ------------------------------------------------------- Battery sagging ----
// The Uno restarts below about 2.7 V, and the HC-SR04 gets unreliable long before.
constexpr uint16_t POWER_LOW_MV = 4000;      // 5V line below this: give the motors less power
constexpr int16_t POWER_MIN_PWM = 110;       // ...but never less than this
constexpr uint8_t POWER_RAISE_MS = 40;       // give back one PWM step every 40 ms
constexpr int16_t POWER_RESTART_STEP = 35;   // after a restart: this much less for the rest of the drive
constexpr uint16_t RESTART_REST_MS = 2000;   // after a restart: let the batteries recover before driving on

// --------------------------------------------------------------- Servo ------
// Scan angles are measured from "straight ahead". On this robot a positive angle
// turns the head to the left, so right is negative. If the sonar looks right
// when it should look left, swap the two signs.
constexpr int16_t SERVO_CENTER_TRIM = -25;  // (set: center) degrees added to 90, more = further left
constexpr int16_t SCAN_LEFT_DEG     = 50;   // (set: ldeg)
constexpr int16_t SCAN_RIGHT_DEG    = -50;  // (set: rdeg)
constexpr int16_t SERVO_SETTLE_MS   = 300;  // (set: settle) wait after a move of up to 90 degrees
constexpr int16_t SERVO_MIN_ANGLE   = 5;    // stay off the SG90's end stops,
constexpr int16_t SERVO_MAX_ANGLE   = 175;  // where it stalls and draws a lot of current
constexpr uint16_t SWEEP_HOLD_MS    = 500;  // `s`: pause at each position so you can look
constexpr uint16_t DRIVE_SETTLE_MS  = 15;   // while driving: wait after a move, plus 3 ms per degree

// --------------------------------------------------------------- Sonar ------
// With nothing in range, this robot's sensor holds Echo HIGH for 58.8 ms
// (measured), so 60 ms between pings would leave almost no margin.
constexpr uint16_t SONAR_INTERVAL_MS  = 70;       // time between pings, never below 60
constexpr uint32_t SONAR_TIMEOUT_US   = 30000UL;  // pulseIn timeout (about 5 m)
constexpr uint8_t  SONAR_US_PER_CM    = 58;       // echo time, there and back
constexpr int16_t  SONAR_FAR_CM       = 400;      // reported when nothing is in range
constexpr uint8_t  SONAR_HISTORY      = 5;        // readings kept for the median
constexpr uint8_t  CRUISE_SAMPLES     = 3;        // rolling median, looking straight ahead
constexpr uint8_t  SCAN_SAMPLES       = 3;        // fresh readings per side while scanning
constexpr uint8_t  SONAR_MAX_MISSES   = 5;        // failed pings in a row = sonar fault
constexpr uint16_t SHAKE_EVERY_MS     = 2000;     // sonar fault: pause between two head shakes
constexpr uint8_t  SONAR_DUMP_COUNT   = 10;       // `d`: number of readings
constexpr uint16_t SONAR_DUMP_MS      = 250;      // `d`: time between printed readings

// ----------------------------------------------------- Hand-wave start ------
constexpr int16_t  WAVE_NEAR_CM  = 10;    // the hand must be closer than this...
constexpr uint16_t WAVE_HOLD_MS  = 800;   // ...for at least this long (about 1 s)...
constexpr uint16_t WAVE_MAX_MS   = 4000;  // ...but not this long (a wall is not a hand)...
constexpr int16_t  WAVE_CLEAR_CM = 20;    // ...and then move further away than this

// What the hand wave starts. 1 to 4 run one short test and wait again: they are
// for calibrating on the floor without a USB cable.
//   0 = drive   1 = straight (tb)   2 = turn left (rl)   3 = turn right (rr)
//   4 = U-turn (ru)
constexpr int16_t WAVE_ACTION = 0;        // (set: wave)

// --------------------------------------------------- Automatic floor test ---
// With AUTO_FLOOR_TEST = 1 the robot runs the floor test by itself after every
// power-up or reset, WITHOUT a start signal. Only for calibrating on the floor:
// set it back to 0 afterwards. Any `x` on serial cancels it.
constexpr int16_t  AUTO_FLOOR_TEST = 0;     // (set: auto)
constexpr uint16_t FLOOR_WAIT_MS   = 5000;  // time to step back before it drives
constexpr uint16_t FLOOR_REST_MS   = 3000;  // pause between the steps

// -------------------------------------------------------------- Serial ------
constexpr uint32_t SERIAL_BAUD  = 115200UL;
constexpr uint16_t TELEMETRY_MS = 200;    // 5 lines per second
constexpr uint8_t  LINE_MAX     = 32;     // longest command line, including the final 0
