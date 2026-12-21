#include <unity.h>
#include "pending.h"
using namespace mtg;

void setUp() {}
void tearDown() {}

static Target T() { return Target{CounterKind::Life, 0, 0}; }

void test_pending_due_after_2000ms() {
  Pending p;
  p.setTarget(T());
  p.add(-1, 1000);
  p.add(-2, 2500);
  TEST_ASSERT_FALSE(p.due(4499));
  TEST_ASSERT_TRUE(p.due(4500));
  TEST_ASSERT_EQUAL_INT16(-3, p.take());
  TEST_ASSERT_EQUAL_INT16(0, p.value());
  TEST_ASSERT_TRUE(p.hasTarget());
}

void test_pending_zero_never_due() {
  Pending p;
  p.setTarget(T());
  p.add(1, 0);
  p.add(-1, 10);
  TEST_ASSERT_FALSE(p.due(10000));
}

void test_pending_wraparound() {
  Pending p;
  p.setTarget(T());
  p.add(1, 0xFFFFFF00u);
  TEST_ASSERT_TRUE(p.due(0xFFFFFF00u + 2000u));
  TEST_ASSERT_FALSE(p.due(0xFFFFFF00u + 1999u));
}

void test_pending_clear_resets() {
  Pending p;
  TEST_ASSERT_FALSE(p.hasTarget());
  p.setTarget(T());
  p.add(5, 0);
  p.clearTarget();
  TEST_ASSERT_FALSE(p.hasTarget());
  TEST_ASSERT_EQUAL_INT16(0, p.value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_pending_due_after_2000ms);
  RUN_TEST(test_pending_zero_never_due);
  RUN_TEST(test_pending_wraparound);
  RUN_TEST(test_pending_clear_resets);
  return UNITY_END();
}
