#pragma once
#include <cstdint>
#include "game.h"

namespace mtg {

constexpr uint32_t kCommitDelayMs = 2000;

class Pending {
 public:
  void setTarget(Target t);
  void clearTarget();
  bool hasTarget() const { return has_; }
  Target target() const { return target_; }
  void add(int16_t delta, uint32_t nowMs);
  int16_t value() const { return value_; }
  bool due(uint32_t nowMs) const;
  int16_t take();

 private:
  Target target_{CounterKind::Life, 0, 0};
  bool has_ = false;
  int16_t value_ = 0;
  uint32_t lastAdd_ = 0;
};

}  // namespace mtg
