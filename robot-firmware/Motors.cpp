#include "Motors.h"

#include "Settings.h"
#include "config.h"

void Motors::begin() {
  left_ = {PIN_LEFT_PWM, PIN_LEFT_IN1, PIN_LEFT_IN2, 0, 0, 0};
  right_ = {PIN_RIGHT_PWM, PIN_RIGHT_IN3, PIN_RIGHT_IN4, 0, 0, 0};
  beginSide(left_);
  beginSide(right_);
}

void Motors::setSpeeds(int16_t left, int16_t right) {
  left_.target = constrain(left, -255, 255);
  right_.target = constrain(right, -255, 255);
}

void Motors::stop() {
  brake(left_);
  brake(right_);
}

void Motors::update() {
  const uint32_t now = millis();
  const uint32_t elapsed = now - lastRampMs_;
  if (elapsed < RAMP_TICK_MS) return;
  lastRampMs_ = now;

  // The step follows the real elapsed time, so a sonar ping (up to 30 ms)
  // does not stretch the ramp.
  const int32_t step = 255L * static_cast<int32_t>(min(elapsed, 100UL)) / settings.rampMs;
  const int16_t maxStep = static_cast<int16_t>(max(step, 1L));

  rampSide(left_, maxStep);
  rampSide(right_, maxStep);
  apply(left_, settings.leftTrim, settings.invertLeft != 0);
  apply(right_, settings.rightTrim, settings.invertRight != 0);
}

bool Motors::isStopped() const {
  return left_.target == 0 && left_.current == 0 &&
         right_.target == 0 && right_.current == 0;
}

void Motors::beginSide(Side& side) {
  const uint8_t pins[] = {side.pwmPin, side.forwardPin, side.reversePin};
  for (uint8_t pin : pins) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
  }
}

// L298N brake: both inputs equal while the enable pin is HIGH. This shorts the
// motor, so it stops faster than by just cutting the PWM.
void Motors::brake(Side& side) {
  side.target = 0;
  side.current = 0;
  side.output = 0;
  digitalWrite(side.forwardPin, LOW);
  digitalWrite(side.reversePin, LOW);
  digitalWrite(side.pwmPin, HIGH);
}

void Motors::rampSide(Side& side, int16_t maxStep) {
  const int16_t difference = side.target - side.current;
  side.current += constrain(difference, -maxStep, maxStep);
}

void Motors::apply(Side& side, int16_t trimPercent, bool inverted) {
  if (side.current == 0) {
    if (side.output != 0) brake(side);  // the ramp just reached zero
    return;
  }

  // Trim first, then the deadband: below minPwm the motor only hums and stalls.
  const int32_t trimmed = static_cast<int32_t>(abs(side.current)) * (100 + trimPercent) / 100;
  const int16_t pwm = static_cast<int16_t>(
      constrain(trimmed, static_cast<int32_t>(settings.minPwm), 255L));
  const int16_t output = side.current > 0 ? pwm : -pwm;
  if (output == side.output) return;

  const bool directionChanged = (output > 0) != (side.output > 0) || side.output == 0;
  if (directionChanged) {
    const bool forward = (output > 0) != inverted;
    digitalWrite(side.pwmPin, LOW);  // never switch direction under power
    digitalWrite(side.forwardPin, forward ? HIGH : LOW);
    digitalWrite(side.reversePin, forward ? LOW : HIGH);
  }
  analogWrite(side.pwmPin, pwm);
  side.output = output;
}
