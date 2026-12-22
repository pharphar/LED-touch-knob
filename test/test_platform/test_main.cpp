#include <unity.h>

#include <cstring>

#include "persist.h"
#include "platform.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

static void refreshCrc(uint8_t* b) {
  uint32_t c = crc32(b, kSysEncodedSize - 4);
  for (int i = 0; i < 4; i++) b[kSysEncodedSize - 4 + i] = static_cast<uint8_t>(c >> (8 * i));
}

void test_sys_defaults() {
  SysSettings s = defaultSys();
  TEST_ASSERT_EQUAL_UINT8(2, s.brightnessStep);
  TEST_ASSERT_TRUE(s.haptics);
  TEST_ASSERT_EQUAL((int)AppId::Mtg, (int)s.lastApp);
}

void test_sys_roundtrip() {
  SysSettings in{4, false, AppId::Pomodoro};
  uint8_t buf[16];
  TEST_ASSERT_EQUAL(kSysEncodedSize, encodeSys(in, buf, sizeof(buf)));
  SysSettings out = defaultSys();
  TEST_ASSERT_TRUE(decodeSys(buf, kSysEncodedSize, out));
  TEST_ASSERT_EQUAL_UINT8(4, out.brightnessStep);
  TEST_ASSERT_FALSE(out.haptics);
  TEST_ASSERT_EQUAL((int)AppId::Pomodoro, (int)out.lastApp);
  TEST_ASSERT_EQUAL(0, encodeSys(in, buf, kSysEncodedSize - 1));
}

static void expectRejected(const uint8_t* buf, size_t len) {
  SysSettings out{1, false, AppId::Pomodoro};
  TEST_ASSERT_FALSE(decodeSys(buf, len, out));
  TEST_ASSERT_EQUAL_UINT8(1, out.brightnessStep);  // out urørt
  TEST_ASSERT_FALSE(out.haptics);
  TEST_ASSERT_EQUAL((int)AppId::Pomodoro, (int)out.lastApp);
}

void test_sys_rejects_bad_crc_version_and_app() {
  uint8_t good[kSysEncodedSize];
  encodeSys(defaultSys(), good, sizeof(good));
  uint8_t b[kSysEncodedSize];

  std::memcpy(b, good, sizeof(b));
  b[kSysEncodedSize - 1] ^= 1;  // crc
  expectRejected(b, sizeof(b));

  std::memcpy(b, good, sizeof(b));
  b[0] ^= 0xFF;  // version
  refreshCrc(b);
  expectRejected(b, sizeof(b));

  std::memcpy(b, good, sizeof(b));
  b[2] = kBrightnessSteps;
  refreshCrc(b);
  expectRejected(b, sizeof(b));

  std::memcpy(b, good, sizeof(b));
  b[3] = 2;  // haptics
  refreshCrc(b);
  expectRejected(b, sizeof(b));

  std::memcpy(b, good, sizeof(b));
  b[4] = kAppCount;  // app
  refreshCrc(b);
  expectRejected(b, sizeof(b));

  expectRejected(good, sizeof(good) - 1);
  expectRejected(nullptr, sizeof(good));
}

// Første opstart efter opdateringen: MTG's gemte lysstyrke og haptik overtages.
void test_sys_from_mtg_takes_brightness_and_haptics() {
  SysSettings s = sysFromMtg(Settings{4, false});
  TEST_ASSERT_EQUAL_UINT8(4, s.brightnessStep);
  TEST_ASSERT_FALSE(s.haptics);
  TEST_ASSERT_EQUAL((int)AppId::Mtg, (int)s.lastApp);
}

void test_sys_from_mtg_clamps_brightness() {
  SysSettings s = sysFromMtg(Settings{200, true});
  TEST_ASSERT_EQUAL_UINT8(kBrightnessSteps - 1, s.brightnessStep);
  TEST_ASSERT_TRUE(s.haptics);
}

void test_same_sys_compares_every_field() {
  const SysSettings a{1, true, AppId::Mtg};
  TEST_ASSERT_TRUE(sameSys(a, a));
  TEST_ASSERT_FALSE(sameSys(a, SysSettings{2, true, AppId::Mtg}));
  TEST_ASSERT_FALSE(sameSys(a, SysSettings{1, false, AppId::Mtg}));
  TEST_ASSERT_FALSE(sameSys(a, SysSettings{1, true, AppId::Pomodoro}));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sys_defaults);
  RUN_TEST(test_sys_roundtrip);
  RUN_TEST(test_sys_rejects_bad_crc_version_and_app);
  RUN_TEST(test_sys_from_mtg_takes_brightness_and_haptics);
  RUN_TEST(test_sys_from_mtg_clamps_brightness);
  RUN_TEST(test_same_sys_compares_every_field);
  return UNITY_END();
}
