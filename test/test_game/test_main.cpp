#include <unity.h>
#include "game.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

void test_make_config_start_life() {
  TEST_ASSERT_EQUAL(20, makeConfig(Format::Standard, 2).startLife);
  TEST_ASSERT_EQUAL(40, makeConfig(Format::Commander, 4).startLife);
  TEST_ASSERT_EQUAL(1,  makeConfig(Format::Custom, 2, 0).startLife);
  TEST_ASSERT_EQUAL(99, makeConfig(Format::Custom, 2, 150).startLife);
  TEST_ASSERT_EQUAL(2,  makeConfig(Format::Standard, 1).players);
  TEST_ASSERT_EQUAL(4,  makeConfig(Format::Standard, 7).players);
}

void test_new_game_resets_all() {
  auto g = newGame(makeConfig(Format::Commander, 4));
  for (int i = 0; i < 4; i++) {
    TEST_ASSERT_EQUAL(40, g.p[i].life);
    TEST_ASSERT_EQUAL(0, g.p[i].poison);
    for (int s = 0; s < 4; s++) TEST_ASSERT_EQUAL(0, g.p[i].cmd[s]);
  }
}

void test_life_clamps_and_goes_negative() {
  auto g = newGame(makeConfig(Format::Standard, 2));
  TEST_ASSERT_EQUAL(-25, apply(g, {CounterKind::Life, 0, 0}, -25).applied);
  TEST_ASSERT_EQUAL(-5, g.p[0].life);
  auto r = apply(g, {CounterKind::Life, 0, 0}, -200);
  TEST_ASSERT_EQUAL(kLifeMin, g.p[0].life);
  TEST_ASSERT_TRUE(r.hitLimit);
  TEST_ASSERT_EQUAL(kLifeMin - -5, r.applied);
  apply(g, {CounterKind::Life, 1, 0}, 2000);
  TEST_ASSERT_EQUAL(kLifeMax, g.p[1].life);
}

void test_poison_floor_zero() {
  auto g = newGame(makeConfig(Format::Standard, 2));
  auto r = apply(g, {CounterKind::Poison, 0, 0}, -1);
  TEST_ASSERT_EQUAL(0, r.applied);
  TEST_ASSERT_TRUE(r.hitLimit);
  TEST_ASSERT_EQUAL(0, g.p[0].poison);
}

void test_poison_lethal_at_10() {
  auto g = newGame(makeConfig(Format::Standard, 2));
  apply(g, {CounterKind::Poison, 0, 0}, 9);
  TEST_ASSERT_FALSE(isLethal(g, 0));
  auto r = apply(g, {CounterKind::Poison, 0, 0}, 1);
  TEST_ASSERT_TRUE(r.becameLethal);
  TEST_ASSERT_TRUE(isLethal(g, 0));
  r = apply(g, {CounterKind::Poison, 0, 0}, 1);
  TEST_ASSERT_FALSE(r.becameLethal);
}

void test_commander_damage_also_reduces_life() {
  auto g = newGame(makeConfig(Format::Commander, 4));
  auto r = apply(g, {CounterKind::Commander, 0, 2}, 3);
  TEST_ASSERT_EQUAL(3, g.p[0].cmd[2]);
  TEST_ASSERT_EQUAL(37, g.p[0].life);
  TEST_ASSERT_TRUE(r.lifeAlsoChanged);
  apply(g, {CounterKind::Commander, 0, 2}, -1);
  TEST_ASSERT_EQUAL(2, g.p[0].cmd[2]);
  TEST_ASSERT_EQUAL(38, g.p[0].life);
}

void test_commander_invalid_targets() {
  auto g = newGame(makeConfig(Format::Commander, 3));
  Target bad[] = {{CounterKind::Commander, 0, 0}, {CounterKind::Commander, 0, 3},
                  {CounterKind::Commander, 3, 0}};
  for (auto t : bad) {
    TEST_ASSERT_FALSE(validTarget(g, t));
    auto r = apply(g, t, 5);
    TEST_ASSERT_EQUAL(0, r.applied);
    TEST_ASSERT_FALSE(r.hitLimit);
    TEST_ASSERT_FALSE(r.lifeAlsoChanged);
    TEST_ASSERT_FALSE(r.becameLethal);
  }
  auto s = newGame(makeConfig(Format::Standard, 3));
  Target t{CounterKind::Commander, 0, 1};
  TEST_ASSERT_FALSE(validTarget(s, t));
  TEST_ASSERT_EQUAL(0, apply(s, t, 5).applied);
  TEST_ASSERT_EQUAL(0, s.p[0].cmd[1]);
  TEST_ASSERT_EQUAL(20, s.p[0].life);
  for (int i = 0; i < 3; i++) TEST_ASSERT_EQUAL(40, g.p[i].life);
}

void test_cmd_warning_and_lethal() {
  auto g = newGame(makeConfig(Format::Commander, 2));
  apply(g, {CounterKind::Commander, 0, 1}, 14);
  TEST_ASSERT_FALSE(cmdWarning(g, 0));
  TEST_ASSERT_FALSE(isLethal(g, 0));
  apply(g, {CounterKind::Commander, 0, 1}, 1);
  TEST_ASSERT_TRUE(cmdWarning(g, 0));
  TEST_ASSERT_FALSE(isLethal(g, 0));
  apply(g, {CounterKind::Commander, 0, 1}, 5);
  TEST_ASSERT_FALSE(isLethal(g, 0));
  auto r = apply(g, {CounterKind::Commander, 0, 1}, 1);
  TEST_ASSERT_TRUE(r.becameLethal);
  TEST_ASSERT_TRUE(isLethal(g, 0));
}

void test_life_not_lethal_and_cmd_clamp() {
  auto g = newGame(makeConfig(Format::Standard, 2));
  auto r = apply(g, {CounterKind::Life, 0, 0}, -20);
  TEST_ASSERT_FALSE(r.becameLethal);  // life 0 is not "lethal state" (spec 4.3)
  TEST_ASSERT_FALSE(isLethal(g, 0));
  auto c = newGame(makeConfig(Format::Commander, 2));
  apply(c, {CounterKind::Commander, 0, 1}, 95);
  auto r2 = apply(c, {CounterKind::Commander, 0, 1}, 10);
  TEST_ASSERT_EQUAL(4, r2.applied);
  TEST_ASSERT_TRUE(r2.hitLimit);
  TEST_ASSERT_EQUAL(99, c.p[0].cmd[1]);
  TEST_ASSERT_EQUAL(99, counterMax({CounterKind::Poison, 0, 0}));
  TEST_ASSERT_EQUAL(kLifeMin, counterMin({CounterKind::Life, 0, 0}));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_make_config_start_life);
  RUN_TEST(test_new_game_resets_all);
  RUN_TEST(test_life_clamps_and_goes_negative);
  RUN_TEST(test_poison_floor_zero);
  RUN_TEST(test_poison_lethal_at_10);
  RUN_TEST(test_commander_damage_also_reduces_life);
  RUN_TEST(test_commander_invalid_targets);
  RUN_TEST(test_cmd_warning_and_lethal);
  RUN_TEST(test_life_not_lethal_and_cmd_clamp);
  return UNITY_END();
}
