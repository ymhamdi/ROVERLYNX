// Console - serial commands, telemetry and the boot banner.
// Long answers (`p` and `h`) are sent in small pieces that fit the serial
// buffer, so printing never holds up the robot.
#pragma once

#include <Arduino.h>

#include "Motors.h"
#include "Robot.h"
#include "Settings.h"
#include "config.h"

class Console {
 public:
  Console(Robot& robot, const Motors& motors);

  // Call once in setup(), after Serial.begin().
  void printBanner(SettingsSource source);

  // Call on every pass of loop().
  void update();

 private:
  enum class Report : uint8_t { NONE, SETTINGS, HELP };

  void readInput();
  void handleLine();
  void handleSet(char* name, char* value);
  void beginReport(Report report);
  void continueReport();
  void printTelemetry();

  Robot& robot_;
  const Motors& motors_;

  char line_[LINE_MAX];
  uint8_t length_ = 0;
  bool tooLong_ = false;

  Report report_ = Report::NONE;
  uint16_t reportPosition_ = 0;
  uint32_t lastTelemetryMs_ = 0;
};
