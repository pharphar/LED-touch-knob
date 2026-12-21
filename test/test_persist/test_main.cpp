#include <unity.h>

#include <cstring>

#include "persist.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

static void put32(uint8_t* b, uint32_t v) {
  for (int i = 0; i < 4; i++) b[i] = static_cast<uint8_t>(v >> (8 * i));
}
static void refreshCrc(uint8_t* b) { put32(b + kEncodedSize - 4, crc32(b, kEncodedSize - 4)); }

static SavedData sample() {
  SavedData d = defaultSaved();
  d.settings.brightnessStep = 4;
  d.settings.haptics = false;
  d.lastConfig = makeConfig(Format::Custom, 3, 25);
  d.hasGame = true;
  d.game = newGame(makeConfig(Format::Commander, 3));
  d.game.p[0].life = -42;
  d.game.p[1].life = 999;
  d.game.p[1].poison = 7;
  d.game.p[2].cmd[0] = 15;
  d.game.p[2].cmd[1] = 99;
  return d;
}

void test_crc32_known_vector() {
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, crc32(reinterpret_cast<const uint8_t*>("123456789"), 9));
}

void test_defaults() {
  SavedData d = defaultSaved();
  TEST_ASSERT_EQUAL(2, d.settings.brightnessStep);
  TEST_ASSERT_TRUE(d.settings.haptics);
  TEST_ASSERT_FALSE(d.hasGame);
  TEST_ASSERT_EQUAL(40, d.lastConfig.startLife);
  TEST_ASSERT_EQUAL(4, d.lastConfig.players);
  TEST_ASSERT_EQUAL(60, brightnessPercent(2));
  TEST_ASSERT_EQUAL(20, brightnessPercent(0));
}

void test_roundtrip() {
  SavedData d = sample(), o = defaultSaved();
  uint8_t buf[kEncodedMax];
  TEST_ASSERT_EQUAL(kEncodedSize, encode(d, buf, sizeof buf));
  TEST_ASSERT_TRUE(decode(buf, kEncodedSize, o));
  TEST_ASSERT_EQUAL(4, o.settings.brightnessStep);
  TEST_ASSERT_FALSE(o.settings.haptics);
  TEST_ASSERT_EQUAL(Format::Custom, o.lastConfig.format);
  TEST_ASSERT_EQUAL(25, o.lastConfig.startLife);
  TEST_ASSERT_EQUAL(3, o.lastConfig.players);
  TEST_ASSERT_TRUE(o.hasGame);
  TEST_ASSERT_EQUAL(Format::Commander, o.game.config.format);
  TEST_ASSERT_EQUAL(40, o.game.config.startLife);
  TEST_ASSERT_EQUAL(3, o.game.config.players);
  for (int i = 0; i < kMaxPlayers; i++) {
    TEST_ASSERT_EQUAL(d.game.p[i].life, o.game.p[i].life);
    TEST_ASSERT_EQUAL(d.game.p[i].poison, o.game.p[i].poison);
    for (int s = 0; s < kMaxPlayers; s++) TEST_ASSERT_EQUAL(d.game.p[i].cmd[s], o.game.p[i].cmd[s]);
  }
  TEST_ASSERT_EQUAL(-42, o.game.p[0].life);
}

void test_encode_small_cap() {
  uint8_t buf[kEncodedMax];
  TEST_ASSERT_EQUAL(0, encode(sample(), buf, kEncodedSize - 1));
}

void test_decode_rejects_bad_crc() {
  uint8_t buf[kEncodedMax];
  encode(sample(), buf, sizeof buf);
  buf[12] ^= 0x01;
  SavedData o = defaultSaved();
  TEST_ASSERT_FALSE(decode(buf, kEncodedSize, o));
}

void test_decode_rejects_truncated_and_long() {
  uint8_t buf[kEncodedMax] = {};
  encode(sample(), buf, sizeof buf);
  SavedData o = defaultSaved();
  TEST_ASSERT_FALSE(decode(buf, kEncodedSize - 1, o));
  TEST_ASSERT_FALSE(decode(buf, kEncodedSize + 1, o));
}

void test_decode_rejects_unknown_version() {
  uint8_t buf[kEncodedMax];
  encode(sample(), buf, sizeof buf);
  buf[0] = 2;
  refreshCrc(buf);
  SavedData o = defaultSaved();
  TEST_ASSERT_FALSE(decode(buf, kEncodedSize, o));
}

// offsets: 2 bright,3 haptics,4 fmt,5 startLife,6 players,7 hasGame,8..10 game cfg,11.. players
static bool rejectsByte(size_t idx, uint8_t val) {
  uint8_t buf[kEncodedMax];
  encode(sample(), buf, sizeof buf);
  buf[idx] = val;
  refreshCrc(buf);
  SavedData o = defaultSaved();
  return !decode(buf, kEncodedSize, o);
}

void test_decode_rejects_out_of_range() {
  TEST_ASSERT_TRUE(rejectsByte(6, 5));    // players
  TEST_ASSERT_TRUE(rejectsByte(6, 1));
  TEST_ASSERT_TRUE(rejectsByte(4, 3));    // format
  TEST_ASSERT_TRUE(rejectsByte(5, 0));    // startLife
  TEST_ASSERT_TRUE(rejectsByte(5, 100));
  TEST_ASSERT_TRUE(rejectsByte(2, 5));    // brightness
  TEST_ASSERT_TRUE(rejectsByte(3, 2));    // haptics
  TEST_ASSERT_TRUE(rejectsByte(7, 2));    // hasGame
  TEST_ASSERT_TRUE(rejectsByte(8, 3));    // game.format
  TEST_ASSERT_TRUE(rejectsByte(9, 0));    // game.startLife
  TEST_ASSERT_TRUE(rejectsByte(10, 5));   // game.players
  TEST_ASSERT_TRUE(rejectsByte(13, 100)); // p0 poison
  TEST_ASSERT_TRUE(rejectsByte(14, 100)); // p0 cmd[0]
  // life out of range: p0 life = 1000 (0x03E8)
  uint8_t buf[kEncodedMax];
  encode(sample(), buf, sizeof buf);
  buf[11] = 0xE8; buf[12] = 0x03;
  refreshCrc(buf);
  SavedData o = defaultSaved();
  TEST_ASSERT_FALSE(decode(buf, kEncodedSize, o));
  // life = -100 (0xFF9C)
  buf[11] = 0x9C; buf[12] = 0xFF;
  refreshCrc(buf);
  TEST_ASSERT_FALSE(decode(buf, kEncodedSize, o));
}

void test_decode_failure_leaves_out_untouched() {
  uint8_t buf[kEncodedMax];
  encode(sample(), buf, sizeof buf);
  buf[3] = 7;  // bad haptics; the 3rd+ fields would otherwise be partially written
  refreshCrc(buf);
  SavedData o = defaultSaved();
  SavedData before = o;
  TEST_ASSERT_FALSE(decode(buf, kEncodedSize, o));
  TEST_ASSERT_EQUAL_MEMORY(&before, &o, sizeof o);
}

void test_throttle() {
  SaveThrottle t;
  TEST_ASSERT_FALSE(t.due(0));
  t.markDirty(0);
  TEST_ASSERT_TRUE(t.due(0));
  t.saved(0);
  TEST_ASSERT_FALSE(t.due(10000));
  t.markDirty(1000);
  TEST_ASSERT_FALSE(t.due(4999));
  TEST_ASSERT_TRUE(t.due(5000));
  t.forceNow();
  TEST_ASSERT_TRUE(t.due(1001));
  t.saved(1001);
  TEST_ASSERT_FALSE(t.due(1002));
}

void test_throttle_wraparound() {
  SaveThrottle t;
  t.saved(0xFFFFFF00u);
  t.markDirty(0xFFFFFF10u);
  TEST_ASSERT_FALSE(t.due(0x00000500u));  // 0x600 ms elapsed
  TEST_ASSERT_TRUE(t.due(0xFFFFFF00u + 5000u));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc32_known_vector);
  RUN_TEST(test_defaults);
  RUN_TEST(test_roundtrip);
  RUN_TEST(test_encode_small_cap);
  RUN_TEST(test_decode_rejects_bad_crc);
  RUN_TEST(test_decode_rejects_truncated_and_long);
  RUN_TEST(test_decode_rejects_unknown_version);
  RUN_TEST(test_decode_rejects_out_of_range);
  RUN_TEST(test_decode_failure_leaves_out_untouched);
  RUN_TEST(test_throttle);
  RUN_TEST(test_throttle_wraparound);
  return UNITY_END();
}
