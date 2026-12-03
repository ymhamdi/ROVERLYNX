// Motors - the two TT motors behind the L298N.
// Speeds go from -255 (full reverse) to 255 (full forward).
#pragma once

#include <Arduino.h>

class Motors {
 public:
  // Call first in setup(): drives every motor pin LOW.
  void begin();

  // Ask for a speed on each side. update() ramps towards it.
  void setSpeeds(int16_t left, int16_t right);

  // Brake both motors immediately, without a ramp.
  void stop();

  // Advance the ramp. Call on every pass of loop().
  void update();

  // True when nothing is moving and nothing is asked for.
  bool isStopped() const;

  // Signed PWM really sent to each side, after trim and deadband.
  int16_t leftPwm() const { return left_.output; }
  int16_t rightPwm() const { return right_.output; }

 private:
  struct Side {
    uint8_t pwmPin, forwardPin, reversePin;
    int16_t target;   // speed asked for
    int16_t current;  // speed reached by the ramp
    int16_t output;   // signed PWM on the pin
  };

  static void beginSide(Side& side);
  static void brake(Side& side);
  static void rampSide(Side& side, int16_t maxStep);
  static void apply(Side& side, int16_t trimPercent, bool inverted);

  Side left_;
  Side right_;
  uint32_t lastRampMs_ = 0;
};
