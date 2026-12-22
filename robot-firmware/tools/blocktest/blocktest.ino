// Power test on a block: finds out what makes the Uno restart, the head, the
// wheels or both. The robot stands on a block with its wheels in the air.
// Uses the robot's own Motors and Scanner code, without the power limit.
// Build and upload it with upload.ps1 in this folder, which copies those files
// next to this one. Afterwards, upload the robot program again.
//
// Over USB (battery OFF):  a = arm the test (clears the old results)
//                          r = print the results
//                          q = run a 10x shorter test now
//                          w = hang on purpose, to check that a restart is logged
//                          x = stop the test
// On battery: once armed, a hand wave starts the test. A restart does not end
// it: the robot rests 2 s and goes on. Results stay in EEPROM until the next a.
#include <EEPROM.h>
#include <avr/wdt.h>

#include "Motors.h"
#include "Scanner.h"
#include "Settings.h"
#include "config.h"

Motors motors;
Scanner scanner;

namespace {

enum : uint8_t { ARMED = 0xA1, RUNNING = 0xB2, DONE = 0xC3, INTERRUPTED = 0xD4 };
constexpr int STATE_ADDRESS = 700;    // after the robot's settings (0) and drive log (400)
constexpr int RESULTS_ADDRESS = 701;  // per part: restarts, lowest 5V in 25 mV steps, finished
enum : uint8_t { RESTARTS, LOWEST, FINISHED };
constexpr uint8_t PART_COUNT = 5;
const uint8_t PART_SECONDS[PART_COUNT] = {10, 30, 30, 30, 20};
constexpr uint16_t PART_REST_MS = 3000;     // between parts, so they do not mix
constexpr uint32_t ALIVE = 0x7E57A11EUL;
const int8_t SWEEP[] = {0, 1, 2, 1, 0, -1, -2, -1};  // like Robot.cpp
constexpr uint16_t SWEEP_STEP_MS = 150;     // about one look while driving

// .noinit: a restart keeps these, switching the battery off does not.
uint32_t alive __attribute__((section(".noinit")));
uint8_t part __attribute__((section(".noinit")));
uint32_t partDoneMs __attribute__((section(".noinit")));
uint8_t speedup __attribute__((section(".noinit")));
volatile uint16_t highestReading __attribute__((section(".noinit")));  // highest = lowest 5V

enum class Mode : uint8_t { IDLE, COUNTDOWN, PART, REST, FINISH };
Mode mode = Mode::IDLE;
uint32_t modeAtMs = 0;
uint32_t lastMs = 0;
uint32_t lastStoreMs = 0;

int addressOf(uint8_t p, uint8_t field) { return RESULTS_ADDRESS + 3 * p + field; }
uint8_t state() { return EEPROM.read(STATE_ADDRESS); }
void setMode(Mode next) { mode = next; modeAtMs = millis(); }

uint16_t mvOf(uint16_t reading) { return reading == 0 ? 0 : static_cast<uint16_t>(1125300UL / reading); }

void storeLowest(uint8_t p, uint16_t reading) {
  const uint16_t mv = mvOf(reading);
  if (mv == 0 || p >= PART_COUNT) return;
  const uint8_t value = static_cast<uint8_t>(min(mv / 25, 254));
  if (value < EEPROM.read(addressOf(p, LOWEST))) EEPROM.update(addressOf(p, LOWEST), value);
}

// Free-running converter: the 1.1 V reference against the 5V line, about 9600
// times a second, so short dips are seen too.
ISR(ADC_vect) {
  const uint16_t reading = ADC;
  if (reading > highestReading) highestReading = reading;
}

void beginAdc() {
  ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
  ADCSRB = 0;
  ADCSRA = _BV(ADEN) | _BV(ADSC) | _BV(ADATE) | _BV(ADIE) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);
  delay(30);  // the reference needs a moment
  highestReading = 0;
}

const __FlashStringHelper* partName(uint8_t p) {
  switch (p) {
    case 0: return F("nothing moves          ");
    case 1: return F("head sweeps            ");
    case 2: return F("wheels steady          ");
    case 3: return F("wheels steer + head    ");
    case 4: return F("wheel kicks, hard start");
  }
  return F("?");
}

void printResults() {
  Serial.print(F("Power test: "));
  switch (state()) {
    case ARMED:       Serial.println(F("armed, waiting for a hand wave")); break;
    case RUNNING:     Serial.println(F("running")); break;
    case DONE:        Serial.println(F("finished")); break;
    case INTERRUPTED: Serial.println(F("interrupted (battery off or x)")); break;
    default:          Serial.println(F("not armed, send a")); return;
  }
  Serial.println(F("part                        time  restarts  lowest 5V  finished"));
  for (uint8_t p = 0; p < PART_COUNT; p++) {
    Serial.print(p + 1);
    Serial.print(' ');
    Serial.print(partName(p));
    Serial.print(F("  "));
    Serial.print(PART_SECONDS[p]);
    Serial.print(F(" s  "));
    Serial.print(EEPROM.read(addressOf(p, RESTARTS)));
    Serial.print(F("         "));
    const uint8_t lowest = EEPROM.read(addressOf(p, LOWEST));
    if (lowest == 255) {
      Serial.print(F("-   "));
    } else {
      Serial.print(lowest * 25 / 1000.0, 2);
      Serial.print(F(" V"));
    }
    Serial.print(F("     "));
    Serial.println(EEPROM.read(addressOf(p, FINISHED)) == 1 ? F("yes") : F("no"));
  }
}

void stopAll() {
  motors.stop();
  settings.rampMs = RAMP_MS;
  scanner.center();
}

void arm() {
  for (uint8_t p = 0; p < PART_COUNT; p++) {
    EEPROM.update(addressOf(p, RESTARTS), 0);
    EEPROM.update(addressOf(p, LOWEST), 255);
    EEPROM.update(addressOf(p, FINISHED), 0);
  }
  EEPROM.update(STATE_ADDRESS, ARMED);
}

void startTest(uint8_t speed) {
  arm();
  EEPROM.update(STATE_ADDRESS, RUNNING);
  part = 0;
  partDoneMs = 0;
  speedup = speed;
  alive = ALIVE;
  Serial.println(F("Test starts"));
  scanner.lookLeft();  // "here we go": left, right, center
  setMode(Mode::COUNTDOWN);
}

// Nothing close, then a hand closer than WAVE_NEAR_CM for about 1 s, then away.
bool isWaveComplete() {
  static uint32_t lastPingMs = 0;
  static uint32_t nearSinceMs = 0;
  if (millis() - lastPingMs < SONAR_INTERVAL_MS) return false;
  lastPingMs = millis();
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  const uint32_t echoUs = pulseIn(PIN_ECHO, HIGH, SONAR_TIMEOUT_US);
  const int16_t cm = echoUs == 0 ? SONAR_FAR_CM : static_cast<int16_t>(echoUs / SONAR_US_PER_CM);
  if (cm < WAVE_NEAR_CM) {
    if (nearSinceMs == 0) nearSinceMs = millis();
  } else if (cm > WAVE_CLEAR_CM && nearSinceMs != 0) {
    const uint32_t held = millis() - nearSinceMs;
    nearSinceMs = 0;
    return held >= WAVE_HOLD_MS && held <= WAVE_MAX_MS;
  }
  return false;
}

// What each part does, t ms into it.
void runPart(uint8_t p, uint32_t t) {
  const bool sweeps = p == 1 || p == 3;
  if (sweeps) scanner.look(SWEEP[(t / SWEEP_STEP_MS) % sizeof(SWEEP)]);
  switch (p) {
    case 2:
      motors.setSpeeds(settings.cruiseSpeed, settings.cruiseSpeed);
      break;
    case 3:  // like driving: straight, curve right, straight, curve left
      switch ((t / 1500) % 4) {
        case 1:  motors.setSpeeds(settings.turnSpeed, 0); break;
        case 3:  motors.setSpeeds(0, settings.turnSpeed); break;
        default: motors.setSpeeds(settings.cruiseSpeed, settings.cruiseSpeed); break;
      }
      break;
    case 4:  // full power from standstill in 50 ms, like a wheel that is blocked
      settings.rampMs = 50;
      if (t % 1000 < 400) {
        motors.setSpeeds(255, 255);
      } else {
        motors.stop();
      }
      break;
  }
}

void handleSerial() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    const bool isIdle = mode == Mode::IDLE;
    if (c == 'x' && !isIdle) {
      stopAll();
      alive = 0;
      EEPROM.update(STATE_ADDRESS, INTERRUPTED);
      setMode(Mode::IDLE);
      Serial.println(F("Stopped"));
    } else if (c == 'a' && isIdle) {
      arm();
      Serial.println(F("Armed. Battery OFF, unplug USB, robot on a block, battery ON, hand wave"));
    } else if (c == 'r') {
      printResults();
    } else if (c == 'q' && isIdle) {
      startTest(10);
    } else if (c == 'w') {
      Serial.println(F("Hanging on purpose"));
      Serial.flush();
      for (;;) {}
    }
  }
}

}  // namespace

void setup() {
  const uint16_t highestBeforeRestart = highestReading;
  motors.begin();
  MCUSR = 0;
  wdt_enable(WDTO_1S);
  Serial.begin(SERIAL_BAUD);
  loadSettings();
  scanner.begin();
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);

  Serial.println();
  Serial.println(F("=== POWER TEST ON A BLOCK === a = arm, r = results, x = stop"));
  if (alive == ALIVE && state() == RUNNING && part < PART_COUNT) {
    const int address = addressOf(part, RESTARTS);
    EEPROM.update(address, min(EEPROM.read(address) + 1, 255));
    storeLowest(part, highestBeforeRestart);
    Serial.print(F("Restarted in part "));
    Serial.print(part + 1);
    Serial.println(F(", going on in 2 s"));
    setMode(Mode::REST);
    modeAtMs = millis() + PART_REST_MS / speedup - RESTART_REST_MS / speedup;  // a 2 s rest
  } else {
    alive = 0;
    if (state() == RUNNING) EEPROM.update(STATE_ADDRESS, INTERRUPTED);
  }
  beginAdc();
  printResults();
}

void loop() {
  wdt_reset();
  handleSerial();
  motors.update();
  const uint32_t now = millis();

  switch (mode) {
    case Mode::IDLE:
      if (state() == ARMED && isWaveComplete()) startTest(1);
      break;

    case Mode::COUNTDOWN: {
      const uint32_t t = now - modeAtMs;
      if (t >= 2400) {
        setMode(Mode::REST);
        modeAtMs = now - PART_REST_MS;  // no rest before the first part
      } else if (t >= 1400) {
        scanner.center();
      } else if (t >= 700) {
        scanner.lookRight();
      }
      break;
    }

    case Mode::REST:
      if (static_cast<int32_t>(now - modeAtMs) < static_cast<int32_t>(PART_REST_MS / speedup)) break;
      if (partDoneMs == 0) highestReading = 0;  // a new part: measure from here
      lastMs = now;
      lastStoreMs = now;
      Serial.print(F("Part "));
      Serial.print(part + 1);
      Serial.print(F(": "));
      Serial.println(partName(part));
      setMode(Mode::PART);
      break;

    case Mode::PART:
      partDoneMs += (now - lastMs) * speedup;
      lastMs = now;
      runPart(part, partDoneMs);
      if (now - lastStoreMs >= 1000) {
        lastStoreMs = now;
        storeLowest(part, highestReading);
      }
      if (partDoneMs >= PART_SECONDS[part] * 1000UL) {
        stopAll();
        storeLowest(part, highestReading);
        EEPROM.update(addressOf(part, FINISHED), 1);
        part++;
        partDoneMs = 0;
        setMode(part == PART_COUNT ? Mode::FINISH : Mode::REST);
      }
      break;

    case Mode::FINISH: {
      // "Finished": the head shakes three times, then everything stays still.
      const uint32_t t = now - modeAtMs;
      if (alive == ALIVE) {
        alive = 0;
        EEPROM.update(STATE_ADDRESS, DONE);
        Serial.println(F("Test finished"));
      }
      if (t >= 2100) {
        scanner.center();
        printResults();
        setMode(Mode::IDLE);
      } else if ((t / 350) % 2 == 0) {
        scanner.lookLeft();
      } else {
        scanner.lookRight();
      }
      break;
    }
  }
}
