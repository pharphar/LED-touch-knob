#include "platform.h"

#include "persist.h"  // crc32, lysstyrketrin

namespace mtg {

namespace {
constexpr uint16_t kSysVersion = 1;
}

SysSettings defaultSys() { return {kDefaultBrightnessStep, true, AppId::Mtg}; }

SysSettings sysFromMtg(const Settings& mtg) {
  const uint8_t step = mtg.brightnessStep < kBrightnessSteps ? mtg.brightnessStep : kBrightnessSteps - 1;
  return {step, mtg.haptics, AppId::Mtg};
}

bool sameSys(const SysSettings& a, const SysSettings& b) {
  return a.brightnessStep == b.brightnessStep && a.haptics == b.haptics && a.lastApp == b.lastApp;
}

size_t encodeSys(const SysSettings& s, uint8_t* buf, size_t cap) {
  if (cap < kSysEncodedSize) return 0;
  buf[0] = static_cast<uint8_t>(kSysVersion);
  buf[1] = static_cast<uint8_t>(kSysVersion >> 8);
  buf[2] = s.brightnessStep;
  buf[3] = s.haptics ? 1 : 0;
  buf[4] = static_cast<uint8_t>(s.lastApp);
  uint32_t c = crc32(buf, 5);
  for (int i = 0; i < 4; i++) buf[5 + i] = static_cast<uint8_t>(c >> (8 * i));
  return kSysEncodedSize;
}

bool decodeSys(const uint8_t* buf, size_t len, SysSettings& out) {
  if (buf == nullptr || len != kSysEncodedSize) return false;
  uint32_t c = 0;
  for (int i = 0; i < 4; i++) c |= static_cast<uint32_t>(buf[5 + i]) << (8 * i);
  if (crc32(buf, 5) != c) return false;
  if ((buf[0] | (buf[1] << 8)) != kSysVersion) return false;
  if (buf[2] >= kBrightnessSteps || buf[3] > 1 || buf[4] >= kAppCount) return false;
  out = {buf[2], buf[3] == 1, static_cast<AppId>(buf[4])};
  return true;
}

}  // namespace mtg
