#pragma once
#include <cstddef>
#include <cstdint>

#include "power.h"  // PowerPolicy og kDefaultPolicy

namespace mtg {

// Fælles for alle apps (startskærm, MTG, pomodoro).
enum class AppId : uint8_t { Mtg, Pomodoro };
constexpr uint8_t kAppCount = 2;

struct SysSettings { uint8_t brightnessStep; bool haptics; AppId lastApp; };
SysSettings defaultSys();

// Layout: 2 version + 3 felter + 4 crc.
constexpr size_t kSysEncodedSize = 9;
size_t encodeSys(const SysSettings& s, uint8_t* buf, size_t cap);    // 0 if cap < kSysEncodedSize
bool decodeSys(const uint8_t* buf, size_t len, SysSettings& out);    // false -> out untouched

}  // namespace mtg
