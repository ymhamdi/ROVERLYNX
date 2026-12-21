#include "Scanner.h"

#include "Settings.h"
#include "config.h"

void Scanner::begin() {
  servo_.attach(PIN_SERVO);
  angle_ = centerAngle();
  servo_.write(angle_);
  // The real starting position is unknown, so allow for a full swing.
  movedAtMs_ = millis();
  waitMs_ = 2 * settings.servoSettleMs;
  shortWaitMs_ = waitMs_;
}

void Scanner::center() { moveTo(centerAngle()); }
void Scanner::lookLeft() { moveTo(centerAngle() + settings.scanLeftDeg); }
void Scanner::lookRight() { moveTo(centerAngle() + settings.scanRightDeg); }

void Scanner::look(int8_t sector) {
  const int16_t side = sector > 0 ? settings.scanLeftDeg : settings.scanRightDeg;
  moveTo(centerAngle() + side * abs(sector) / 2);
}

bool Scanner::isSettled() const { return millis() - movedAtMs_ >= waitMs_; }

bool Scanner::hasArrived() const { return millis() - movedAtMs_ >= shortWaitMs_; }

bool Scanner::isCentered() const { return angle_ == centerAngle(); }

int16_t Scanner::centerAngle() { return 90 + settings.servoCenterTrim; }

void Scanner::moveTo(int16_t angle) {
  angle = constrain(angle, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
  const int16_t travel = abs(angle - angle_);
  if (travel == 0) return;

  angle_ = angle;
  servo_.write(angle);
  movedAtMs_ = millis();
  // servoSettleMs is enough for up to 90 degrees. The left-to-right swing is
  // longer, so it gets proportionally more time.
  const int32_t wait = static_cast<int32_t>(settings.servoSettleMs) * max(travel, 90) / 90;
  waitMs_ = static_cast<uint16_t>(wait);
  shortWaitMs_ = DRIVE_SETTLE_MS + 3 * travel;
}
