#include "history.h"

namespace mtg {

void History::push(const GameState& g) {
  buf_[head_] = g;
  head_ = (head_ + 1) % kUndoDepth;
  if (count_ < kUndoDepth) ++count_;
}

bool History::pop(GameState& out) {
  if (count_ == 0) return false;
  head_ = (head_ + kUndoDepth - 1) % kUndoDepth;
  out = buf_[head_];
  --count_;
  return true;
}

}  // namespace mtg
