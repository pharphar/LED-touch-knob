#include <unity.h>

#include <cstring>

#include "persist.h"
#include "pomo_persist.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

namespace {

constexpr uint32_t kMin = 60000;

PomoSaved sample() {
  return PomoSaved{{50, 10, 30, 3, false}, Phase::LongBreak, PomoState::Paused, 90 * kMin, 3, 0xABCD};
}

void assertEqual(const PomoSaved& a, const PomoSaved& b) {
  TEST_ASSERT_EQUAL(a.config.focusMin, b.config.focusMin);
  TEST_ASSERT_EQUAL(a.config.breakMin, b.config.breakMin);
  TEST_ASSERT_EQUAL(a.config.longMin, b.config.longMin);
  TEST_ASSERT_EQUAL(a.config.rounds, b.config.rounds);
  TEST_ASSERT_EQUAL(a.config.alarm, b.config.alarm);
  TEST_ASSERT_TRUE(a.phase == b.phase);
  TEST_ASSERT_TRUE(a.state == b.state);
  TEST_ASSERT_EQUAL_UINT32(a.remainingMs, b.remainingMs);
  TEST_ASSERT_EQUAL(a.roundDone, b.roundDone);
  TEST_ASSERT_EQUAL_UINT16(a.completed, b.completed);
}

void refreshCrc(uint8_t* buf) {
  const uint32_t c = crc32(buf, kPomoEncodedSize - 4);
  for (int i = 0; i < 4; i++) buf[kPomoEncodedSize - 4 + i] = static_cast<uint8_t>(c >> (8 * i));
}

// A valid record with one byte changed (and the CRC fixed) must be rejected and leave `out` alone.
void assertRejectsByte(size_t index, uint8_t value) {
  uint8_t buf[kPomoEncodedSize];
  encodePomo(sample(), buf, sizeof buf);
  buf[index] = value;
  refreshCrc(buf);
  PomoSaved out = sample();
  out.completed = 7;
  TEST_ASSERT_FALSE(decodePomo(buf, sizeof buf, out));
  TEST_ASSERT_EQUAL_UINT16(7, out.completed);
}

}  // namespace

void test_roundtrip() {
  uint8_t buf[kPomoEncodedSize];
  TEST_ASSERT_EQUAL(0, encodePomo(sample(), buf, sizeof buf - 1));
  TEST_ASSERT_EQUAL(kPomoEncodedSize, encodePomo(sample(), buf, sizeof buf));
  PomoSaved out{};
  TEST_ASSERT_TRUE(decodePomo(buf, sizeof buf, out));
  assertEqual(sample(), out);
}

void test_running_saved_as_paused() {
  Pomodoro p(defaultPomoConfig(), 0);
  p.onTap(1000);
  const PomoSaved s = p.toSaved(1000 + 10 * kMin);
  TEST_ASSERT_TRUE(s.state == PomoState::Paused);
  TEST_ASSERT_TRUE(s.phase == Phase::Focus);
  TEST_ASSERT_EQUAL_UINT32(15 * kMin, s.remainingMs);
  TEST_ASSERT_TRUE(p.state() == PomoState::Running);  // saving does not touch the timer

  Pomodoro q = Pomodoro::fromSaved(s, 5);
  TEST_ASSERT_TRUE(q.state() == PomoState::Paused);
  TEST_ASSERT_TRUE(q.screen() == PomoScreen::Timer);
  TEST_ASSERT_EQUAL_UINT32(15 * kMin, q.remainingMs(100 * kMin));
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, q.periodMs());
  q.onTap(100 * kMin);
  TEST_ASSERT_TRUE(q.state() == PomoState::Running);
  TEST_ASSERT_EQUAL_UINT32(14 * kMin, q.remainingMs(101 * kMin));
}

void test_paused_longer_than_config_keeps_time() {
  Pomodoro p(defaultPomoConfig(), 0);
  p.onEncoder(15, 0);  // one-off 40 min
  p.onTap(0);
  Pomodoro q = Pomodoro::fromSaved(p.toSaved(kMin), 0);
  TEST_ASSERT_EQUAL_UINT32(39 * kMin, q.remainingMs(0));
  TEST_ASSERT_EQUAL_UINT32(39 * kMin, q.periodMs());  // the ring never shows more than full
}

void test_alarm_saved_as_waiting_next() {
  Pomodoro p(defaultPomoConfig(), 0);
  p.onTap(0);
  p.onTimer(25 * kMin);
  TEST_ASSERT_TRUE(p.state() == PomoState::Alarm);
  const PomoSaved s = p.toSaved(26 * kMin);
  TEST_ASSERT_TRUE(s.state == PomoState::Waiting);
  TEST_ASSERT_TRUE(s.phase == Phase::Break);
  TEST_ASSERT_EQUAL(1, s.roundDone);
  TEST_ASSERT_EQUAL(1, s.completed);

  Pomodoro q = Pomodoro::fromSaved(s, 0);
  TEST_ASSERT_TRUE(q.state() == PomoState::Waiting);
  TEST_ASSERT_TRUE(q.phase() == Phase::Break);
  TEST_ASSERT_EQUAL_UINT32(5 * kMin, q.remainingMs(0));
  TEST_ASSERT_EQUAL(1, q.roundDone());
  TEST_ASSERT_EQUAL(1, q.completedCount());
}

void test_run_out_before_onTimer_saved_as_waiting_next() {
  Pomodoro p(defaultPomoConfig(), 0);
  p.onTap(0);
  const PomoSaved s = p.toSaved(25 * kMin);
  TEST_ASSERT_TRUE(s.state == PomoState::Waiting);
  TEST_ASSERT_TRUE(s.phase == Phase::Break);
  TEST_ASSERT_EQUAL(1, s.completed);
  TEST_ASSERT_TRUE(p.state() == PomoState::Running);
}

void test_waiting_drops_override_and_menu() {
  Pomodoro p(defaultPomoConfig(), 0);
  p.onEncoder(5, 0);
  p.onCenterHold(0);
  Pomodoro q = Pomodoro::fromSaved(p.toSaved(0), 0);
  TEST_ASSERT_TRUE(q.screen() == PomoScreen::Timer);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, q.periodMs());
}

void test_from_saved_never_running_or_alarm() {
  PomoSaved s = sample();
  s.state = PomoState::Running;
  TEST_ASSERT_TRUE(Pomodoro::fromSaved(s, 0).state() == PomoState::Paused);
  s.state = PomoState::Alarm;
  TEST_ASSERT_TRUE(Pomodoro::fromSaved(s, 0).state() == PomoState::Waiting);
}

void test_rejects_bad_crc_version_and_ranges() {
  uint8_t buf[kPomoEncodedSize + 1] = {};
  encodePomo(sample(), buf, sizeof buf);
  PomoSaved out{};
  TEST_ASSERT_FALSE(decodePomo(nullptr, kPomoEncodedSize, out));
  TEST_ASSERT_FALSE(decodePomo(buf, kPomoEncodedSize - 1, out));
  TEST_ASSERT_FALSE(decodePomo(buf, kPomoEncodedSize + 1, out));
  buf[kPomoEncodedSize - 1] ^= 1;
  TEST_ASSERT_FALSE(decodePomo(buf, kPomoEncodedSize, out));
  TEST_ASSERT_EQUAL(0, out.config.focusMin);

  assertRejectsByte(0, 2);  // version
  for (size_t i = 2; i <= 4; i++) {  // focus, break, long break minutes
    assertRejectsByte(i, 0);
    assertRejectsByte(i, 91);
  }
  assertRejectsByte(5, 1);    // rounds
  assertRejectsByte(5, 7);
  assertRejectsByte(6, 2);    // alarm
  assertRejectsByte(7, 3);    // phase
  assertRejectsByte(8, 4);    // state
  assertRejectsByte(12, 1);   // remainingMs above 90 min
  assertRejectsByte(13, 4);   // roundDone above rounds (3)
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_roundtrip);
  RUN_TEST(test_running_saved_as_paused);
  RUN_TEST(test_paused_longer_than_config_keeps_time);
  RUN_TEST(test_alarm_saved_as_waiting_next);
  RUN_TEST(test_run_out_before_onTimer_saved_as_waiting_next);
  RUN_TEST(test_waiting_drops_override_and_menu);
  RUN_TEST(test_from_saved_never_running_or_alarm);
  RUN_TEST(test_rejects_bad_crc_version_and_ranges);
  return UNITY_END();
}
