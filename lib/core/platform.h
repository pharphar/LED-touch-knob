#pragma once
#include <cstddef>
#include <cstdint>

#include "persist.h"  // Settings (MTG) og lysstyrketrin
#include "power.h"    // PowerPolicy og kDefaultPolicy

namespace mtg {

// Fælles for alle apps (startskærm, MTG, pomodoro).
enum class AppId : uint8_t { Mtg, Pomodoro };
constexpr uint8_t kAppCount = 2;

struct SysSettings { uint8_t brightnessStep; bool haptics; AppId lastApp; };
SysSettings defaultSys();
// Første opstart efter opdateringen (ingen sys-blob): MTG's gemte lysstyrke og haptik overtages.
SysSettings sysFromMtg(const Settings& mtg);
bool sameSys(const SysSettings& a, const SysSettings& b);

// Layout: 2 version + 3 felter + 4 crc.
constexpr size_t kSysEncodedSize = 9;
size_t encodeSys(const SysSettings& s, uint8_t* buf, size_t cap);    // 0 if cap < kSysEncodedSize
bool decodeSys(const uint8_t* buf, size_t len, SysSettings& out);    // false -> out untouched

}  // namespace mtg
