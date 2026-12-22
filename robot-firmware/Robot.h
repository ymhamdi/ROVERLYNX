// Robot - the state machine. Nothing in here waits: every update() looks at
// the clock, does one small step and returns.
//
//   WAIT_START --g or hand wave--> CRUISE --obstacle--> TURN --> CRUISE ...
//   CRUISE --stuck or touching--> BACKUP --> SCAN_LEFT --> SCAN_RIGHT
//        --> TURN or U_TURN (dead end) --> CRUISE
//   While in CRUISE the head sweeps like a radar and the robot
//   curves around what it sees. It only reverses when it is stuck.
//   CRUISE --sonar does not answer--> WAIT_START --it answers again--> CRUISE
//   A restart during a drive (batteries sagged) --> WAIT_START --2 s--> CRUISE
//   any state --x--> STOPPED --g--> CRUISE
//   WAIT_START or STOPPED --test command--> TEST --> back where it came from
//   power-up with `auto` = 1 --> TEST (floor test) --> STOPPED
#pragma once

#include <Arduino.h>

#include "Motors.h"
#include "Scanner.h"
#include "Sonar.h"
#include "config.h"

enum class State : uint8_t {
  WAIT_START,  // after power-up or reset: motors off until a start signal
  CRUISE,      // driving forward while the head looks around
  BACKUP,      // braking, then backing up a little
  SCAN_LEFT,   // measuring the left side
  SCAN_RIGHT,  // measuring the right side, then choosing a direction
  TURN,        // tight turn on one standing wheel, until the road ahead is free
  U_TURN,      // both sides blocked: turning about 180 degrees
  STOPPED,     // emergency stop: only `g` starts the robot again
  TEST,        // running one of the test commands below
};

// The motor tests, with the serial command that runs each one.
enum class MotorTest : uint8_t {
  LEFT_WHEEL,   // tl
  RIGHT_WHEEL,  // tr
  STRAIGHT,     // tb
  TURN_LEFT,    // rl
  TURN_RIGHT,   // rr
  U_TURN,       // ru
};

class Robot {
 public:
  Robot(Motors& motors, Sonar& sonar, Scanner& scanner);

  void begin();
  void update();

  // True when the robot is waiting or stopped, with nothing moving.
  bool isIdle() const;

  // Works from any state.
  void emergencyStop();

  // All of these return false and do nothing unless the robot is idle.
  bool start();
  bool testMotors(MotorTest test);
  bool testSweep();   // left, right, center
  bool testCenter();
  bool testSonar();   // print SONAR_DUMP_COUNT readings
  bool testFloor();   // the whole floor test, see FLOOR_TEST in Robot.cpp

  const __FlashStringHelper* stateName() const;

  // Last distance measured straight ahead. While the robot backs up, scans or
  // turns this stays at the value that made it stop.
  int16_t frontCm() const { return frontCm_; }

 private:
  enum class Test : uint8_t { MOTORS, SERVO, SONAR, FLOOR };
  enum class Wave : uint8_t { NEED_CLEAR, NEED_HAND, HOLDING };

  void enter(State next);
  uint32_t timeInState() const { return millis() - enteredAtMs_; }

  // Measure straight ahead. True when frontCm_ has a new filtered value.
  bool pollFront();
  bool isWaveComplete();
  void runWaveAction();
  void beginTest(Test test);

  void updateWaitStart();
  void updateShake();
  void updateCruise();
  void lookAhead();
  void lookNext();
  bool readLook(int16_t& cm) const;
  int8_t sector() const;
  int16_t& seen(int8_t sector) { return seenCm_[sector + 2]; }
  int16_t roomLeft() { return min(seen(2), seen(1)); }
  int16_t roomRight() { return min(seen(-2), seen(-1)); }
  void chooseSide();
  bool isPassing(bool left) const;
  void steer();
  void drive();
  bool isStuck();
  bool stopIfSilent();
  void updateBackup();
  void updateScan();
  void updateTurn(uint16_t shortestMs);
  void updateTest();
  void updateServoTest();
  void updateSonarTest();
  bool isFloorTest() const { return state_ == State::TEST && test_ == Test::FLOOR; }
  void beginFloorStep();
  bool updateFloorTest();  // true when the last step is done

  Motors& motors_;
  Sonar& sonar_;
  Scanner& scanner_;

  State state_ = State::WAIT_START;
  uint32_t enteredAtMs_ = 0;

  int16_t frontCm_ = SONAR_FAR_CM;

  Wave wave_ = Wave::NEED_CLEAR;
  uint32_t waveSinceMs_ = 0;

  uint8_t sweepStep_ = 0;    // position in SWEEP
  int16_t seenCm_[5];        // latest distance per direction, far right first
  int16_t steer_ = 0;  // -100 = hard left, 0 = straight, 100 = hard right
  bool turnRight_ = true;
  uint32_t nearSideMs_[2] = {0, 0};  // when something was last near: right, left
  uint32_t lastTurnMs_ = 0;
  uint8_t clearCount_ = 0;  // readings in a row with a free road, during a turn
  int16_t stuckCm_ = 0;
  uint32_t stuckSinceMs_ = 0;
  bool isDriving_ = false;  // false until the road ahead has been measured
  uint32_t drivingSinceMs_ = 0;
  uint32_t restAfterRestartMs_ = 0;  // when the rest after a restart ends

  uint8_t shakeStep_ = 0;  // 0 = the head is not shaking
  uint32_t lastShakeMs_ = 0;

  Test test_ = Test::MOTORS;
  State stateBeforeTest_ = State::WAIT_START;
  uint16_t testDurationMs_ = 0;
  uint8_t testStep_ = 0;
  uint32_t testStepAtMs_ = 0;
};
