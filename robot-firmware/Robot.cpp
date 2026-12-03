#include "Robot.h"

#include "FloorLog.h"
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

}  // namespace

Robot::Robot(Motors& motors, Sonar& sonar, Scanner& scanner)
    : motors_(motors), sonar_(sonar), scanner_(scanner) {}

void Robot::begin() {
  pinMode(LED_BUILTIN, OUTPUT);
  enter(State::WAIT_START);
  if (settings.autoFloorTest != 0) testFloor();
}

void Robot::update() {
  // The Uno's own L light blinks during the floor test: "the program is running".
  digitalWrite(LED_BUILTIN, isFloorTest() && (millis() / 250) % 2 == 0 ? HIGH : LOW);

  switch (state_) {
    case State::WAIT_START: updateWaitStart(); break;
    case State::CRUISE:     updateCruise(); break;
    case State::BACKUP:     updateBackup(); break;
    case State::SCAN_LEFT:
    case State::SCAN_RIGHT: updateScan(); break;
    case State::TURN:       updateTurn(settings.turnMs); break;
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
  if (isFloorTest()) floorLogCancelled();
  enter(State::STOPPED);
}

bool Robot::start() {
  if (!isIdle()) return false;
  enter(State::CRUISE);
  return true;
}

// Everything that happens once, at the moment a state begins.
void Robot::enter(State next) {
  state_ = next;
  enteredAtMs_ = millis();

  switch (next) {
    case State::WAIT_START:
      sonar_.clear();
      wave_ = Wave::NEED_CLEAR;
      break;
    case State::CRUISE:
      // The motors are stopped here, so the servo may move. updateCruise()
      // only starts them once the servo has settled and the road is measured.
      scanner_.center();
      sonar_.clear();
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
      if (leftCm_ >= rightCm_) {
        motors_.setSpeeds(-settings.turnSpeed, settings.turnSpeed);
      } else {
        motors_.setSpeeds(settings.turnSpeed, -settings.turnSpeed);
      }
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
  scanner_.center();  // does nothing unless `set center` just changed it
  if (pollFront() && isWaveComplete()) {
    Serial.println(F("Hand wave: starting"));
    runWaveAction();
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

void Robot::updateCruise() {
  if (!scanner_.isCentered()) {
    // `set center` was used while driving. Stop before moving the servo, and
    // never keep driving without looking ahead.
    motors_.stop();
    enter(State::CRUISE);
    return;
  }
  // No decision without a new filtered reading. After entering CRUISE this
  // also keeps the motors off until the servo has settled.
  if (!pollFront()) return;

  if (sonar_.isSilent()) {
    // Without a sonar every road looks clear, so do not drive at all.
    emergencyStop();
    Serial.println(F("STOPPED: sonar does not answer, check its wires"));
    return;
  }
  if (frontCm_ < settings.stopCm) {
    enter(State::BACKUP);
    return;
  }
  const int16_t speed = frontCm_ < settings.slowCm ? settings.slowSpeed : settings.cruiseSpeed;
  motors_.setSpeeds(speed, speed);
}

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
    leftCm_ = distance;
    enter(State::SCAN_RIGHT);
    return;
  }

  rightCm_ = distance;
  const bool bothBlocked = leftCm_ < settings.sideCm && rightCm_ < settings.sideCm;
  Serial.print(F("Scan: left="));
  Serial.print(leftCm_);
  Serial.print(F(" right="));
  Serial.print(rightCm_);
  Serial.println(bothBlocked ? F(" -> U-turn")
                             : (leftCm_ >= rightCm_ ? F(" -> turn left") : F(" -> turn right")));
  enter(bothBlocked ? State::U_TURN : State::TURN);
}

void Robot::updateTurn(uint16_t durationMs) {
  if (timeInState() < durationMs) return;
  motors_.stop();
  enter(State::CRUISE);
}

// ---------------------------------------------------------------- Tests ------

void Robot::beginTest(Test test) {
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
  floorLogSample();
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
