#include "Sonar.h"

void Sonar::begin() {
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  clear();
}

void Sonar::clear() {
  next_ = 0;
  count_ = 0;
}

bool Sonar::update() {
  const uint32_t now = millis();
  if (now - lastPingMs_ < SONAR_INTERVAL_MS) return false;
  lastPingMs_ = now;

  // SONAR_INTERVAL_MS is long enough for Echo to be LOW again by now. If it is
  // still HIGH, the line is stuck and a ping would tell us nothing.
  const bool stuck = digitalRead(PIN_ECHO) == HIGH;
  uint32_t echoUs = 0;
  if (!stuck) {
    digitalWrite(PIN_TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(PIN_TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_TRIG, LOW);
    echoUs = pulseIn(PIN_ECHO, HIGH, SONAR_TIMEOUT_US);
  }

  int16_t cm = SONAR_FAR_CM;  // a timeout means nothing in range
  if (echoUs > 0) {
    cm = static_cast<int16_t>(min(echoUs / SONAR_US_PER_CM, static_cast<uint32_t>(SONAR_FAR_CM)));
    misses_ = 0;
  } else if (!stuck && digitalRead(PIN_ECHO) == HIGH) {
    // Echo went HIGH and is still waiting for an echo that is not coming. A
    // working HC-SR04 does this when the road is clear.
    misses_ = 0;
  } else if (misses_ < SONAR_MAX_MISSES) {
    // Echo never went HIGH, or never came back down: not a working sensor.
    misses_++;
  }

  history_[next_] = cm;
  next_ = (next_ + 1) % SONAR_HISTORY;
  if (count_ < SONAR_HISTORY) count_++;
  return true;
}

int16_t Sonar::last() const { return count_ > 0 ? newest(0) : SONAR_FAR_CM; }

int16_t Sonar::median(uint8_t n) const {
  int16_t sorted[SONAR_HISTORY];
  for (uint8_t i = 0; i < n; i++) {  // insertion sort, n is 5 at most
    const int16_t value = newest(i);
    uint8_t j = i;
    for (; j > 0 && sorted[j - 1] > value; j--) sorted[j] = sorted[j - 1];
    sorted[j] = value;
  }
  return sorted[n / 2];
}

int16_t Sonar::closest(uint8_t n) const {
  int16_t smallest = newest(0);
  for (uint8_t i = 1; i < n; i++) smallest = min(smallest, newest(i));
  return smallest;
}

int16_t Sonar::newest(uint8_t age) const {
  return history_[(next_ + SONAR_HISTORY - 1 - age) % SONAR_HISTORY];
}
