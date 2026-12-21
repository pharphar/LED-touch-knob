#include <unity.h>

#include "geometry.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

void test_hit_4p() {
  TEST_ASSERT_EQUAL(0, hitTest(180, 340, 4));
  TEST_ASSERT_EQUAL(1, hitTest(20, 180, 4));
  TEST_ASSERT_EQUAL(2, hitTest(180, 20, 4));
  TEST_ASSERT_EQUAL(3, hitTest(340, 180, 4));
  TEST_ASSERT_EQUAL(kHitCenter, hitTest(180, 180, 4));
  TEST_ASSERT_EQUAL(kHitCenter, hitTest(180 + 64, 180, 4));
}

void test_hit_2p_3p() {
  TEST_ASSERT_EQUAL(1, hitTest(180, 20, 2));
  TEST_ASSERT_EQUAL(0, hitTest(180, 340, 3));
  TEST_ASSERT_EQUAL(1, hitTest(76, 120, 3));  // 120 deg from bottom, clockwise
}

void test_ring_offset() { TEST_ASSERT_EQUAL(0, ringHitTest(20, 180, 3, 90)); }

void test_seat_angles() {
  TEST_ASSERT_EQUAL(270, seatAngleDeg(3, 4));
  TEST_ASSERT_EQUAL(240, seatAngleDeg(2, 3));
}

void test_outside_circle_maps_to_nearest() { TEST_ASSERT_EQUAL(0, hitTest(185, 359, 4)); }

void test_center_zone_boundary() {
  TEST_ASSERT_TRUE(inCenterZone(244, 180));
  TEST_ASSERT_FALSE(inCenterZone(245, 180));
  TEST_ASSERT_TRUE(inCenterZone(180, 180));
}

void test_zero_count_guards() {
  TEST_ASSERT_EQUAL(0, seatAngleDeg(0, 0));
  TEST_ASSERT_EQUAL(0, seatAngleDeg(3, 0));
  TEST_ASSERT_EQUAL(kHitCenter, ringHitTest(180, 340, 0, 0));
  TEST_ASSERT_EQUAL(kHitCenter, hitTest(20, 180, 0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_hit_4p);
  RUN_TEST(test_hit_2p_3p);
  RUN_TEST(test_ring_offset);
  RUN_TEST(test_seat_angles);
  RUN_TEST(test_outside_circle_maps_to_nearest);
  RUN_TEST(test_center_zone_boundary);
  RUN_TEST(test_zero_count_guards);
  return UNITY_END();
}
