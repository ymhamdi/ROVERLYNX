// 2WD obstacle-avoiding robot - Arduino Uno, L298N, SG90, HC-SR04.
// Pins and settings: config.h. Behaviour: Robot.cpp. Commands: Console.cpp.

#include "Console.h"
#include "Motors.h"
#include "Power.h"
#include "Robot.h"
#include "Scanner.h"
#include "Settings.h"
#include "Sonar.h"
#include "config.h"

Motors motors;
Sonar sonar;
Scanner scanner;
Robot robot(motors, sonar, scanner);
Console console(robot, motors);

void setup() {
  motors.begin();  // first of all, so the motor pins are LOW as early as possible
  powerBegin();
  Serial.begin(SERIAL_BAUD);
  console.printBanner(loadSettings());
  sonar.begin();
  scanner.begin();
  robot.begin();
}

// No delays here: each update() does what is due and returns. The longest pause
// is a sonar ping with nothing in range (30 ms).
void loop() {
  powerUpdate();
  console.update();
  robot.update();
  motors.update();
}
