#include "pending.h"

namespace mtg {

void Pending::setTarget(Target t) {
  target_ = t;
  has_ = true;
  value_ = 0;
}

void Pending::clearTarget() {
  has_ = false;
  value_ = 0;
}

void Pending::add(int16_t delta, uint32_t nowMs) {
  value_ = static_cast<int16_t>(value_ + delta);
  lastAdd_ = nowMs;
}

bool Pending::due(uint32_t nowMs) const {
  return value_ != 0 && static_cast<uint32_t>(nowMs - lastAdd_) >= kCommitDelayMs;
}

int16_t Pending::take() {
  int16_t v = value_;
  value_ = 0;
  return v;
}

}  // namespace mtg
