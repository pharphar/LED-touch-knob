#pragma once
#include <cstddef>
#include <cstdint>

#include "pomodoro.h"

namespace mtg {

// What survives a power loss. The one-off length and the menu are not saved.
struct PomoSaved {
  PomoConfig config;
  Phase phase;
  PomoState state;       // Waiting or Paused when written by Pomodoro::toSaved
  uint32_t remainingMs;  // Paused: time left; otherwise 0
  uint8_t roundDone;
  uint16_t completed;
};

// Layout: 2 version + 5 config + phase + state + 4 remaining + roundDone + 2 completed + 4 crc.
constexpr size_t kPomoEncodedSize = 20;
static_assert(kPomoEncodedSize <= kEncodedMax, "encoded record must fit the storage buffer");
size_t encodePomo(const PomoSaved& s, uint8_t* buf, size_t cap);    // 0 if cap < kPomoEncodedSize
bool decodePomo(const uint8_t* buf, size_t len, PomoSaved& out);    // false -> out untouched

}  // namespace mtg
