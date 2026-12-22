#include "Robot.h"

#include "FloorLog.h"
#include "Power.h"
#include "Settings.h"

namespace {

enum class FloorStep : uint8_t {
  REST, WAIT, LOOK_LEFT, LOOK_RIGHT, LOOK_AHEAD, FORWARD, TURN_LEFT, TURN_RIGHT, FINISH
};

// The floor test, in order. The head moves before every drive, so even if the
// wheels stay still you can see that the Uno is running.
const FloorStep FLOOR_TEST[] PROGMEM = {
    // "I am on": the head looks left, right and ahead, then 5 s to step back.
    FloorStep::REST, FloorStep::LOOK_LEFT, FloorStep::LOOK_RIGHT, FloorStep::LOOK_AHEAD,
    FloorStep::WAIT,
    // 1. Drive straight for TEST_MS.
    FloorStep::FORWARD, FloorStep::REST,
    // 2. Head left, then one left turn of TURN_MS.
    FloorStep::LOOK_LEFT, FloorStep::LOOK_AHEAD, FloorStep::TURN_LEFT, FloorStep::REST,
    // 3. Head right, then one right turn of TURN_MS.
    FloorStep::LOOK_RIGHT, FloorStep::LOOK_AHEAD, FloorStep::TURN_RIGHT, FloorStep::REST,
    // "Finished": the head looks left and right twice.
    FloorStep::FINISH,
    FloorStep::LOOK_LEFT, FloorStep::LOOK_RIGHT, FloorStep::LOOK_LEFT, FloorStep::LOOK_RIGHT,
    FloorStep::LOOK_AHEAD,
};
constexpr uint8_t FLOOR_STEP_COUNT = sizeof(FLOOR_TEST) / sizeof(FLOOR_TEST[0]);

// Where the head looks, one after the other, while driving. See Scanner::look().
const int8_t SWEEP[] PROGMEM = {0, 1, 2, 1, 0, -1, -2, -1};

constexpr int16_t SIDE_MARGIN_CM = 15;  // how much more room makes a side better

// 0 = at `start` or further away, 100 = at `full` or closer.
int16_t closeness(int16_t cm, int16_t start, int16_t full) {
  if (cm >= start) return 0;
  if (cm <= full) return 100;
  return static_cast<int32_t>(start - cm) * 100 / (start - full);
}

}  // namespace

Robot::Robot(Motors& motors, Sonar& sonar, Scanner& scanner)
    : motors_(motors), sonar_(sonar), scanner_(scanner) {}

void Robot::begin() {
  enter(State::WAIT_START);
  if (powerIsDriving()) {
    // The batteries sagged and the Uno restarted. Only switching the battery off
    // (or an x) ends a drive, so go on without a new start signal, after a rest
    // that lets the batteries recover. updateWaitStart() does the rest.
    floorLogCount(DriveEvent::RESTART);
    restAfterRestartMs_ = millis() + RESTART_REST_MS;
  } else if (settings.autoFloorTest != 0) {
    testFloor();
  }
}

void Robot::update() {
  if (powerIsDriving()) floorLogDriving();

  switch (state_) {
    case State::WAIT_START: updateWaitStart(); break;
    case State::CRUISE:     updateCruise(); break;
    case State::BACKUP:     updateBackup(); break;
    case State::SCAN_LEFT:
    case State::SCAN_RIGHT: updateScan(); break;
    case State::TURN:       updateTurn(SHORTEST_TURN_MS); break;
    case State::U_TURN:     updateTurn(settings.uTurnMs); break;
    case State::STOPPED:    pollFront(); break;  // for telemetry only
    case State::TEST:       updateTest(); break;
  }
}

bool Robot::isIdle() const {
  return state_ == State::WAIT_START || state_ == State::STOPPED;
}

void Robot::emergencyStop() {
  motors_.stop();
  powerSetDriving(false);
  if (isFloorTest()) floorLogCancelled();
  enter(State::STOPPED);
}

bool Robot::start() {
  if (!isIdle()) return false;
  lastTurnMs_ = 0;
  floorLogRecord(FloorProgress::DRIVING);
  powerSetDriving(true);
  enter(State::CRUISE);
  return true;
}

// Everything that happens once, at the moment a state begins.
void Robot::enter(State next) {
  state_ = next;
  enteredAtMs_ = millis();
  shakeStep_ = 0;

  switch (next) {
    case State::WAIT_START:
      sonar_.clear();
      wave_ = Wave::NEED_CLEAR;
      break;
    case State::CRUISE:
      // The motors are stopped here. updateCruise() starts them once the road
      // ahead has been measured.
      lookAhead();
      steer_ = 0;
      isDriving_ = false;
      stuckCm_ = SONAR_FAR_CM;
      for (int16_t& cm : seenCm_) cm = SONAR_FAR_CM;
      break;
    case State::BACKUP:
      motors_.stop();
      break;
    case State::SCAN_LEFT:
      scanner_.lookLeft();
      sonar_.clear();
      break;
    case State::SCAN_RIGHT:
      scanner_.lookRight();
      sonar_.clear();
      break;
    case State::TURN:
    case State::U_TURN:
      lookAhead();  // updateTurn() drives the motors
      clearCount_ = 0;
      break;
    case State::STOPPED:
      sonar_.clear();
      break;
    case State::TEST:
      break;
  }
}

bool Robot::pollFront() {
  if (!scanner_.isCentered() || !scanner_.isSettled()) return false;
  if (!sonar_.update() || sonar_.count() < CRUISE_SAMPLES) return false;
  frontCm_ = sonar_.median(CRUISE_SAMPLES);
  return true;
}

// ---------------------------------------------------------- WAIT_START ------

void Robot::updateWaitStart() {
  if (shakeStep_ != 0) {
    updateShake();
    return;
  }
  scanner_.center();  // does nothing unless `set center` just changed it
  if (!pollFront()) return;

  if (sonar_.isSilent()) {
    // The robot cannot see a hand wave and would refuse to drive. Shake the
    // head, so that this shows without a serial monitor.
    if (millis() - lastShakeMs_ >= SHAKE_EVERY_MS) {
      Serial.println(F("Sonar does not answer: check its wires"));
      shakeStep_ = 1;
      scanner_.look(1);
    }
    return;
  }
  // In the middle of a drive: after a restart, or the sonar is answering again.
  if (powerIsDriving()) {
    if (static_cast<int32_t>(millis() - restAfterRestartMs_) < 0) return;
    Serial.println(F("Driving on"));
    enter(State::CRUISE);
    return;
  }
  if (isWaveComplete()) {
    Serial.println(F("Hand wave: starting"));
    runWaveAction();
  }
}

// "No": left, right, left, right, then back to the center.
void Robot::updateShake() {
  if (!scanner_.isSettled()) return;
  shakeStep_++;
  if (shakeStep_ > 4) {
    scanner_.center();
    shakeStep_ = 0;
    lastShakeMs_ = millis();
  } else if (shakeStep_ % 2 == 0) {
    scanner_.look(-1);
  } else {
    scanner_.look(1);
  }
}

// The numbers are explained at WAVE_ACTION in config.h.
void Robot::runWaveAction() {
  switch (settings.waveAction) {
    case 1:  testMotors(MotorTest::STRAIGHT); break;
    case 2:  testMotors(MotorTest::TURN_LEFT); break;
    case 3:  testMotors(MotorTest::TURN_RIGHT); break;
    case 4:  testMotors(MotorTest::U_TURN); break;
    default: start(); break;
  }
}

// A hand wave is: nothing close, then a hand close for about 1 s, then nothing
// close again. Asking for "nothing close" first, and giving up after
// WAVE_MAX_MS, means that booting in front of a wall and then being picked up
// does not count as a wave.
bool Robot::isWaveComplete() {
  const bool isNear = frontCm_ < WAVE_NEAR_CM;
  const bool isClear = frontCm_ > WAVE_CLEAR_CM;

  switch (wave_) {
    case Wave::NEED_CLEAR:
      if (isClear) wave_ = Wave::NEED_HAND;
      break;
    case Wave::NEED_HAND:
      if (isNear) {
        wave_ = Wave::HOLDING;
        waveSinceMs_ = millis();
      }
      break;
    case Wave::HOLDING: {
      const uint32_t held = millis() - waveSinceMs_;
      if (held > WAVE_MAX_MS) {
        wave_ = Wave::NEED_CLEAR;
      } else if (isClear) {
        wave_ = Wave::NEED_HAND;
        return held >= WAVE_HOLD_MS;
      }
      break;
    }
  }
  return false;
}

// -------------------------------------------------------------- Driving ------

// The head sweeps like a radar while the robot drives, and after every look the
// steering is worked out again from everything it has seen. So the robot curves
// around things, and only turns tightly when the road ahead is blocked.
void Robot::updateCruise() {
  int16_t distance;
  if (!scanner_.hasArrived() || !sonar_.update() || stopIfSilent()) return;
  if (!readLook(distance)) return;

  // Almost touching in the same direction as one sweep ago: jammed against it.
  const bool isJammed = distance < TOO_CLOSE_CM && seen(sector()) < TOO_CLOSE_CM;
  seen(sector()) = distance;
  if (sector() == 0) {
    frontCm_ = distance;
  } else if (distance < settings.sideCm) {
    nearSideMs_[sector() > 0] = millis();
  }
  if (isJammed || (sector() == 0 && isStuck())) {
    Serial.println(F("Stuck: backing up"));
    enter(State::BACKUP);
    return;
  }
  if (sector() == 0 && frontCm_ < settings.stopCm) {
    chooseSide();
    Serial.println(turnRight_ ? F("Obstacle: turning right") : F("Obstacle: turning left"));
    enter(frontCm_ < TOO_CLOSE_CM ? State::BACKUP : State::TURN);
    return;
  }
  steer();
  drive();
  lookNext();
}

// One reading is enough for a free road at the side. Straight ahead, and for
// anything near, it takes two, and a third one if those two do not agree.
bool Robot::readLook(int16_t& cm) const {
  const uint8_t count = sonar_.count();
  if (count >= CRUISE_SAMPLES) {
    cm = sonar_.median(CRUISE_SAMPLES);
    return true;
  }
  const bool isEnough = count == 1 && sector() != 0 && sonar_.last() >= HALF_SIDE_CM;
  const bool isAgreed = count == 2 && sonar_.median(2) - sonar_.closest(2) < 20;
  cm = sonar_.last();
  return isEnough || isAgreed;
}

int8_t Robot::sector() const { return static_cast<int8_t>(pgm_read_byte(&SWEEP[sweepStep_])); }

// Which way to go around something ahead. Keeps the direction unless the other
// side is clearly better, so the robot does not swing left and right.
void Robot::chooseSide() {
  if (isPassing(true) != isPassing(false)) {
    turnRight_ = isPassing(true);
    return;
  }
  const bool justTurned = lastTurnMs_ != 0 && millis() - lastTurnMs_ < SAME_TURN_MS;
  if (justTurned) return;
  const int16_t difference = roomRight() - roomLeft();
  if (abs(difference) > SIDE_MARGIN_CM) turnRight_ = difference > 0;
}

// The sonar cannot see what is right beside the robot, so remember it for a
// moment. Otherwise the robot turns back too early and hits it with a wheel.
bool Robot::isPassing(bool left) const {
  return nearSideMs_[left] != 0 && millis() - nearSideMs_[left] < PASSING_MS;
}

// Every near thing pushes the steering away from it, harder when it is closer.
void Robot::steer() {
  int16_t push = closeness(seen(1), HALF_SIDE_CM, HALF_EDGE_CM) -
                 closeness(seen(-1), HALF_SIDE_CM, HALF_EDGE_CM) +
                 closeness(seen(2), settings.sideCm, settings.edgeCm) -
                 closeness(seen(-2), settings.sideCm, settings.edgeCm);
  const int16_t ahead = closeness(frontCm_, settings.slowCm, settings.stopCm);
  if (ahead > 0) {
    chooseSide();
    push += turnRight_ ? ahead : -ahead;
  }
  if ((push > 0 && isPassing(false)) || (push < 0 && isPassing(true))) push = 0;
  steer_ = constrain(push, -100, 100);
}

// True if the distance ahead has not changed for STUCK_MS while driving: the
// wheels are turning on the spot, or blocked by something the sonar cannot see.
bool Robot::isStuck() {
  const uint32_t now = millis();
  const bool hasMoved = frontCm_ >= SONAR_FAR_CM || abs(frontCm_ - stuckCm_) > STUCK_CM;
  if (!isDriving_ || hasMoved) {
    stuckCm_ = frontCm_;
    stuckSinceMs_ = now;
    return false;
  }
  return now - stuckSinceMs_ >= STUCK_MS;
}

// Without a sonar every road looks clear, so do not drive at all. In
// WAIT_START the head shows the fault, and the robot drives on by itself as soon
// as the sonar answers again.
bool Robot::stopIfSilent() {
  if (!sonar_.isSilent()) return false;
  Serial.println(F("Stopping: sonar does not answer"));
  motors_.stop();
  floorLogCount(DriveEvent::SONAR_LOST);
  enter(State::WAIT_START);
  return true;
}

void Robot::lookAhead() {
  sweepStep_ = 0;
  scanner_.center();
  sonar_.clear();
}

void Robot::lookNext() {
  // The motors draw the most current while they speed up, so the servo waits.
  const bool isSpeedingUp = millis() - drivingSinceMs_ < static_cast<uint32_t>(settings.rampMs);
  if (!isSpeedingUp) {
    sweepStep_ = (sweepStep_ + 1) % sizeof(SWEEP);
    scanner_.look(sector());
  }
  sonar_.clear();
}

// Turn steer_ into wheel speeds. The outer wheel gets a little faster and the
// inner one slower, down to standing still. No wheel ever runs backwards here.
void Robot::drive() {
  if (!isDriving_) {
    isDriving_ = true;
    drivingSinceMs_ = millis();
  }
  const int16_t near = constrain(frontCm_, settings.stopCm, settings.slowCm);
  const int16_t base = map(near, settings.stopCm, settings.slowCm, settings.slowSpeed, settings.cruiseSpeed);
  const int16_t strength = abs(steer_);
  const int16_t outer = base + (settings.turnSpeed - base) * strength / 100;
  int16_t inner = base * (100 - strength) / 100;
  // Below minPwm a wheel only hums, so roll slowly or stand still.
  if (inner < settings.minPwm) inner = strength < 70 ? settings.minPwm : 0;
  motors_.setSpeeds(steer_ >= 0 ? outer : inner, steer_ >= 0 ? inner : outer);
}

// The only place where the robot reverses: it is stuck or touches something.
void Robot::updateBackup() {
  const uint32_t elapsed = timeInState();
  if (elapsed < BRAKE_MS) return;  // stand still before reversing
  if (elapsed < BRAKE_MS + static_cast<uint32_t>(settings.backupMs)) {
    motors_.setSpeeds(-settings.backSpeed, -settings.backSpeed);
    return;
  }
  motors_.stop();
  enter(State::SCAN_LEFT);
}

void Robot::updateScan() {
  if (!scanner_.isSettled()) return;
  sonar_.update();
  if (sonar_.count() < SCAN_SAMPLES) return;
  const int16_t distance = sonar_.median(SCAN_SAMPLES);

  if (state_ == State::SCAN_LEFT) {
    seen(2) = distance;
    enter(State::SCAN_RIGHT);
    return;
  }

  seen(-2) = distance;
  const bool bothBlocked = seen(2) < settings.sideCm && seen(-2) < settings.sideCm;
  if (seen(2) != seen(-2)) turnRight_ = seen(-2) > seen(2);
  Serial.print(F("Scan: left="));
  Serial.print(seen(2));
  Serial.print(F(" right="));
  Serial.print(seen(-2));
  Serial.println(bothBlocked ? F(" -> U-turn")
                             : (turnRight_ ? F(" -> turn right") : F(" -> turn left")));
  enter(bothBlocked ? State::U_TURN : State::TURN);
}

// Tight turn: the outer wheel drives around the inner one, which stands still,
// until the road ahead is free. This does not depend on the floor or on how
// full the batteries are, as a fixed time would.
void Robot::updateTurn(uint16_t shortestMs) {
  const uint32_t elapsed = timeInState();
  if (elapsed >= LONGEST_TURN_MS) {
    Serial.println(F("No way out here: backing up"));
    enter(State::BACKUP);
    return;
  }
  // Push harder the longer it takes, in case the wheel is not turning yet.
  const int16_t speed = static_cast<int16_t>(min(settings.turnSpeed + elapsed / 16, 255UL));
  motors_.setSpeeds(turnRight_ ? speed : 0, turnRight_ ? 0 : speed);

  if (!scanner_.hasArrived() || !sonar_.update() || stopIfSilent()) return;
  clearCount_ = sonar_.last() >= CLEAR_CM ? clearCount_ + 1 : 0;
  if (clearCount_ < 2 || elapsed < shortestMs) return;

  lastTurnMs_ = millis();
  enter(State::CRUISE);
  frontCm_ = sonar_.last();
  drive();  // the road ahead was just measured, so roll on without a stop...
  drivingSinceMs_ -= settings.rampMs;  // ...and start looking around at once
}

// ---------------------------------------------------------------- Tests ------

void Robot::beginTest(Test test) {
  powerSetDriving(false);
  stateBeforeTest_ = state_;
  test_ = test;
  testStep_ = 0;
  testStepAtMs_ = millis();
  enter(State::TEST);
}

bool Robot::testMotors(MotorTest test) {
  // Wait for the servo first: it must not move while the motors speed up.
  if (!isIdle() || !scanner_.isSettled()) return false;
  beginTest(Test::MOTORS);

  const int16_t drive = settings.cruiseSpeed;
  const int16_t turn = settings.turnSpeed;
  testDurationMs_ = settings.testMs;
  switch (test) {
    case MotorTest::LEFT_WHEEL:
      motors_.setSpeeds(drive, 0);
      break;
    case MotorTest::RIGHT_WHEEL:
      motors_.setSpeeds(0, drive);
      break;
    case MotorTest::STRAIGHT:
      motors_.setSpeeds(drive, drive);
      break;
    case MotorTest::TURN_LEFT:
      testDurationMs_ = settings.turnMs;
      motors_.setSpeeds(-turn, turn);
      break;
    case MotorTest::TURN_RIGHT:
      testDurationMs_ = settings.turnMs;
      motors_.setSpeeds(turn, -turn);
      break;
    case MotorTest::U_TURN:
      testDurationMs_ = settings.uTurnMs;
      motors_.setSpeeds(turn, -turn);
      break;
  }
  return true;
}

bool Robot::testSweep() {
  if (!isIdle()) return false;
  beginTest(Test::SERVO);
  scanner_.lookLeft();
  return true;
}

bool Robot::testCenter() {
  if (!isIdle()) return false;
  scanner_.center();
  return true;
}

bool Robot::testSonar() {
  if (!isIdle()) return false;
  beginTest(Test::SONAR);
  sonar_.clear();
  return true;
}

bool Robot::testFloor() {
  if (!isIdle()) return false;
  beginTest(Test::FLOOR);
  stateBeforeTest_ = State::STOPPED;  // one run only, and no hand wave afterwards
  floorLogRecord(FloorProgress::STARTED);
  beginFloorStep();
  return true;
}

void Robot::updateTest() {
  bool done = false;
  switch (test_) {
    case Test::MOTORS:
      done = timeInState() >= testDurationMs_;
      if (done) motors_.stop();
      break;
    case Test::SERVO:
      updateServoTest();
      done = testStep_ == 3;
      break;
    case Test::SONAR:
      updateSonarTest();
      done = testStep_ == SONAR_DUMP_COUNT;
      break;
    case Test::FLOOR:
      done = updateFloorTest();
      break;
  }
  if (done) {
    Serial.println(F("Test done"));
    enter(stateBeforeTest_);
  }
}

// Steps: 0 = looking left, 1 = looking right, 2 = back to center, 3 = done.
void Robot::updateServoTest() {
  if (!scanner_.isSettled() || millis() - testStepAtMs_ < SWEEP_HOLD_MS) return;
  testStepAtMs_ = millis();
  testStep_++;
  if (testStep_ == 1) scanner_.lookRight();
  if (testStep_ == 2) scanner_.center();
}

// Each step prints one raw (unfiltered) reading.
void Robot::updateSonarTest() {
  if (millis() - testStepAtMs_ < SONAR_DUMP_MS) return;
  if (!sonar_.update()) return;
  testStepAtMs_ = millis();
  testStep_++;
  Serial.print(F("Sonar "));
  Serial.print(testStep_);
  Serial.print(F(": "));
  if (sonar_.isSilent()) {
    Serial.println(F("no answer, check the wires"));
  } else if (sonar_.last() >= SONAR_FAR_CM) {
    Serial.println(F("nothing in range"));
  } else {
    Serial.print(sonar_.last());
    Serial.println(F(" cm"));
  }
}

// Start the current step of FLOOR_TEST and set how long it lasts.
void Robot::beginFloorStep() {
  const int16_t drive = settings.cruiseSpeed;
  const int16_t turn = settings.turnSpeed;

  testDurationMs_ = SWEEP_HOLD_MS;  // for the head movements
  switch (static_cast<FloorStep>(pgm_read_byte(&FLOOR_TEST[testStep_]))) {
    case FloorStep::REST:
      testDurationMs_ = FLOOR_REST_MS;
      break;
    case FloorStep::WAIT:
      floorLogRecord(FloorProgress::HEAD_MOVED);
      Serial.println(F("Floor test: driving in 5 s"));
      testDurationMs_ = FLOOR_WAIT_MS;
      break;
    case FloorStep::LOOK_LEFT:
      scanner_.lookLeft();
      break;
    case FloorStep::LOOK_RIGHT:
      scanner_.lookRight();
      break;
    case FloorStep::LOOK_AHEAD:
      scanner_.center();
      break;
    case FloorStep::FORWARD:
      floorLogRecord(FloorProgress::FORWARD);
      Serial.println(F("Floor test 1: forward"));
      testDurationMs_ = settings.testMs;
      motors_.setSpeeds(drive, drive);
      break;
    case FloorStep::TURN_LEFT:
      floorLogRecord(FloorProgress::TURN_LEFT);
      Serial.println(F("Floor test 2: turn left"));
      testDurationMs_ = settings.turnMs;
      motors_.setSpeeds(-turn, turn);
      break;
    case FloorStep::TURN_RIGHT:
      floorLogRecord(FloorProgress::TURN_RIGHT);
      Serial.println(F("Floor test 3: turn right"));
      testDurationMs_ = settings.turnMs;
      motors_.setSpeeds(turn, -turn);
      break;
    case FloorStep::FINISH:
      floorLogRecord(FloorProgress::FINISHED);
      Serial.println(F("Floor test: finished"));
      break;
  }
  testStepAtMs_ = millis();
}

bool Robot::updateFloorTest() {
  if (millis() - testStepAtMs_ < testDurationMs_ || !scanner_.isSettled()) return false;
  motors_.stop();
  testStep_++;
  if (testStep_ == FLOOR_STEP_COUNT) return true;
  beginFloorStep();
  return false;
}

const __FlashStringHelper* Robot::stateName() const {
  switch (state_) {
    case State::WAIT_START: return F("WAIT_START");
    case State::CRUISE:     return F("CRUISE");
    case State::BACKUP:     return F("BACKUP");
    case State::SCAN_LEFT:  return F("SCAN_LEFT");
    case State::SCAN_RIGHT: return F("SCAN_RIGHT");
    case State::TURN:       return F("TURN");
    case State::U_TURN:     return F("U_TURN");
    case State::STOPPED:    return F("STOPPED");
    case State::TEST:       return F("TEST");
  }
  return F("?");
}
