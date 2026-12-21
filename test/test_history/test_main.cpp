#include <unity.h>
#include "history.h"
using namespace mtg;

void setUp() {}
void tearDown() {}

static GameState G(int16_t life) {
  GameState g = newGame(makeConfig(Format::Standard, 2));
  g.p[0].life = life;
  return g;
}

void test_history_lifo() {
  History h;
  h.push(G(1));
  h.push(G(2));
  GameState o;
  TEST_ASSERT_TRUE(h.pop(o));
  TEST_ASSERT_EQUAL_INT16(2, o.p[0].life);
  TEST_ASSERT_TRUE(h.pop(o));
  TEST_ASSERT_EQUAL_INT16(1, o.p[0].life);
  TEST_ASSERT_FALSE(h.pop(o));
}

void test_history_caps_at_30() {
  History h;
  for (int i = 0; i <= 30; ++i) h.push(G(i));
  TEST_ASSERT_EQUAL_UINT(30, h.size());
  GameState o;
  int last = -1;
  while (h.pop(o)) last = o.p[0].life;
  TEST_ASSERT_EQUAL_INT(1, last);
}

void test_history_clear() {
  History h;
  h.push(G(1));
  h.clear();
  GameState o;
  TEST_ASSERT_EQUAL_UINT(0, h.size());
  TEST_ASSERT_FALSE(h.pop(o));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_history_lifo);
  RUN_TEST(test_history_caps_at_30);
  RUN_TEST(test_history_clear);
  return UNITY_END();
}
