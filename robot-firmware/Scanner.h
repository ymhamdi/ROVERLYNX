// Scanner - the SG90 servo that points the sonar.
// The servo only has power when the battery switch is ON. It stays attached
// all the time, so it goes to the right position as soon as power arrives.
#pragma once

#include <Arduino.h>
#include <Servo.h>

class Scanner {
 public:
  void begin();

  // Only call these while the motors are stopped: the servo and the motors
  // share the battery, and together they can brown out the Uno.
  void center();
  void lookLeft();
  void lookRight();

  // True once the servo has had time to arrive and stop shaking.
  bool isSettled() const;

  // True if the sonar was last told to point straight ahead.
  bool isCentered() const;

 private:
  static int16_t centerAngle();
  void moveTo(int16_t angle);

  Servo servo_;
  int16_t angle_ = 90;
  uint32_t movedAtMs_ = 0;
  uint16_t waitMs_ = 0;
};
