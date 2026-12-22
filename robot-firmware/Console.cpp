#include "Console.h"

#include "FloorLog.h"
#include "Power.h"

namespace {

const char HELP_TEXT[] PROGMEM =
    "g            start driving\r\n"
    "x            EMERGENCY STOP, works at any time\r\n"
    "tl tr tb     run left / right / both motors forward\r\n"
    "rl rr ru     one turn: left / right / U-turn\r\n"
    "s            sweep the servo: left, right, center\r\n"
    "c            center the servo\r\n"
    "d            print 10 sonar readings\r\n"
    "f            run the whole floor test (the robot DRIVES)\r\n"
    "l            show the last drives and floor tests\r\n"
    "set <p> <v>  change a setting, for example: set cruise 150\r\n"
    "p            print all settings\r\n"
    "save         keep the settings after power-off\r\n"
    "h            this help\r\n";

// Nothing but free space in the serial buffer: one short line will fit.
bool isTxBufferEmpty() { return Serial.availableForWrite() >= SERIAL_TX_BUFFER_SIZE - 1; }

}  // namespace

Console::Console(Robot& robot, const Motors& motors) : robot_(robot), motors_(motors) {}

void Console::printBanner(SettingsSource source) {
  Serial.println();
  Serial.println(F("=== ROBOT BOOT ==="));
  Serial.println(F("Built " __DATE__ " " __TIME__));
  Serial.println(F("If this appears while driving, the Uno reset: power problem"));
  switch (source) {
    case SettingsSource::EEPROM_SAVED:
      Serial.println(F("Settings: loaded from EEPROM"));
      break;
    case SettingsSource::NOTHING_SAVED:
      Serial.println(F("Settings: config.h (nothing saved in EEPROM)"));
      break;
    case SettingsSource::CONFIG_CHANGED:
      Serial.println(F("Settings: config.h (edited since the last save)"));
      break;
  }
  if (powerIsDriving()) {
    Serial.println(F("RESTARTED DURING A DRIVE, DRIVING ON IN 2 S. x = stop"));
  } else if (settings.autoFloorTest != 0) {
    Serial.println(F("FLOOR TEST STARTS BY ITSELF, x = cancel, h = help"));
  } else {
    Serial.println(F("Waiting for g or a hand wave. h = help"));
  }
}

void Console::update() {
  readInput();
  if (report_ != Report::NONE) {
    continueReport();
  } else {
    printTelemetry();
  }
}

// ------------------------------------------------------------- Commands ------

void Console::readInput() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());

    // Emergency stop: acts at once, even in the middle of a line. This is why
    // no command and no setting name may contain an x.
    if (c == 'x' || c == 'X') {
      robot_.emergencyStop();
      length_ = 0;
      tooLong_ = false;
      Serial.println(F("STOPPED. Send g to start again"));
      continue;
    }
    if (c == '\n' || c == '\r') {
      if (tooLong_) {
        Serial.println(F("Line too long"));
      } else if (length_ > 0) {
        line_[length_] = '\0';
        handleLine();
      }
      length_ = 0;
      tooLong_ = false;
    } else if (length_ < LINE_MAX - 1) {
      line_[length_++] = c;
    } else {
      tooLong_ = true;
    }
  }
}

void Console::handleLine() {
  const char* command = strtok(line_, " ");
  if (command == nullptr) return;  // only spaces

  const auto is = [command](const __FlashStringHelper* name) {
    return strcmp_P(command, reinterpret_cast<const char*>(name)) == 0;
  };

  bool accepted = true;
  if (is(F("g"))) {
    accepted = robot_.start();
  } else if (is(F("tl"))) {
    accepted = robot_.testMotors(MotorTest::LEFT_WHEEL);
  } else if (is(F("tr"))) {
    accepted = robot_.testMotors(MotorTest::RIGHT_WHEEL);
  } else if (is(F("tb"))) {
    accepted = robot_.testMotors(MotorTest::STRAIGHT);
  } else if (is(F("rl"))) {
    accepted = robot_.testMotors(MotorTest::TURN_LEFT);
  } else if (is(F("rr"))) {
    accepted = robot_.testMotors(MotorTest::TURN_RIGHT);
  } else if (is(F("ru"))) {
    accepted = robot_.testMotors(MotorTest::U_TURN);
  } else if (is(F("s"))) {
    accepted = robot_.testSweep();
  } else if (is(F("c"))) {
    accepted = robot_.testCenter();
  } else if (is(F("d"))) {
    accepted = robot_.testSonar();
  } else if (is(F("f"))) {
    accepted = robot_.testFloor();
  } else if (is(F("l"))) {
    accepted = robot_.isIdle();  // a long answer, so only while nothing moves
    if (accepted) floorLogPrint();
  } else if (is(F("save"))) {
    accepted = robot_.isIdle();  // writing EEPROM is slow, never do it while moving
    if (accepted) saveSettings();
  } else if (is(F("set"))) {
    char* name = strtok(nullptr, " ");
    char* value = strtok(nullptr, " ");
    handleSet(name, value);
    return;
  } else if (is(F("p"))) {
    beginReport(Report::SETTINGS);
    return;
  } else if (is(F("h"))) {
    beginReport(Report::HELP);
    return;
  } else {
    Serial.println(F("Unknown command, h = help"));
    return;
  }

  Serial.print(accepted ? F("OK ") : F("Busy, wait or send x, then retry: "));
  Serial.println(command);
}

void Console::handleSet(char* name, char* value) {
  char* end = nullptr;
  const long number = value != nullptr ? strtol(value, &end, 10) : 0;
  if (value == nullptr || end == value || *end != '\0') {
    Serial.println(F("Usage: set <name> <whole number>"));
    return;
  }
  switch (setSetting(name, number)) {
    case SetResult::OK:
      break;
    case SetResult::OUT_OF_RANGE:
      Serial.print(F("Out of range, still "));
      break;
    case SetResult::UNKNOWN_NAME:
      Serial.println(F("Unknown setting, p = list"));
      return;
  }
  printSetting(name);
}

// --------------------------------------------------------------- Output ------

void Console::beginReport(Report report) {
  report_ = report;
  reportPosition_ = 0;
}

void Console::continueReport() {
  if (report_ == Report::SETTINGS) {
    if (!isTxBufferEmpty()) return;
    printSetting(static_cast<uint8_t>(reportPosition_++));
    if (reportPosition_ == settingsCount()) report_ = Report::NONE;
    return;
  }

  while (Serial.availableForWrite() > 0) {
    const char c = static_cast<char>(pgm_read_byte(&HELP_TEXT[reportPosition_++]));
    if (c == '\0') {
      report_ = Report::NONE;
      return;
    }
    Serial.write(c);
  }
}

// One line, for example: [CRUISE] front=123 L=190 R=190 mV=4950
void Console::printTelemetry() {
  const uint32_t now = millis();
  if (now - lastTelemetryMs_ < TELEMETRY_MS || !isTxBufferEmpty()) return;
  lastTelemetryMs_ = now;

  Serial.print('[');
  Serial.print(robot_.stateName());
  Serial.print(F("] front="));
  Serial.print(robot_.frontCm());
  Serial.print(F(" L="));
  Serial.print(motors_.leftPwm());
  Serial.print(F(" R="));
  Serial.print(motors_.rightPwm());
  Serial.print(F(" mV="));
  Serial.println(powerMv());
}
