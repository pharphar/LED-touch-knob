#pragma once
#include <cstddef>
#include <cstdint>

#include "game.h"

namespace mtg {

constexpr uint16_t kSchemaVersion = 1;
constexpr uint8_t kBrightnessSteps = 5, kDefaultBrightnessStep = 2;
uint8_t brightnessPercent(uint8_t step);  // 20*(step+1)

struct Settings { uint8_t brightnessStep; bool haptics; };
struct SavedData { Settings settings; GameConfig lastConfig; bool hasGame; GameState game; };
SavedData defaultSaved();

// Layout: 8 header + 3 game.config + 4*7 players + 4 crc = 43 bytes.
constexpr size_t kEncodedSize = 43;
constexpr size_t kEncodedMax = 64;
static_assert(kEncodedSize <= kEncodedMax, "encoded record must fit the storage buffer");
size_t encode(const SavedData& d, uint8_t* buf, size_t cap);  // 0 if cap < kEncodedSize
bool decode(const uint8_t* buf, size_t len, SavedData& out);  // false -> out untouched
uint32_t crc32(const uint8_t* data, size_t len);

constexpr uint32_t kMinSaveIntervalMs = 5000;
class SaveThrottle {
 public:
  void markDirty(uint32_t nowMs);
  void forceNow();
  bool due(uint32_t nowMs) const;
  void saved(uint32_t nowMs);

 private:
  bool dirty_ = false, forced_ = false, everSaved_ = false;
  uint32_t lastSave_ = 0;
};

}  // namespace mtg
