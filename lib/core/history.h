#pragma once
#include <cstddef>
#include "game.h"

namespace mtg {

constexpr size_t kUndoDepth = 30;

class History {
 public:
  void push(const GameState& g);
  bool pop(GameState& out);
  size_t size() const { return count_; }
  void clear() { head_ = 0; count_ = 0; }

 private:
  GameState buf_[kUndoDepth];
  size_t head_ = 0;   // next write slot
  size_t count_ = 0;
};

}  // namespace mtg
