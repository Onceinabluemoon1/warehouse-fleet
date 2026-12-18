#include <gtest/gtest.h>

#include "fleet/clock.hpp"

using namespace fleet;

TEST(FakeClock, MovesOnlyWhenAdvanced) {
  FakeClock clock(100);
  EXPECT_EQ(clock.now(), 100);
  EXPECT_EQ(clock.now(), 100);
  clock.advance_ms(3);
  EXPECT_EQ(clock.now(), 100 + 3 * kNsPerMs);
}

TEST(FakeClock, RefusesToGoBackwards) {
  FakeClock clock;
  EXPECT_THROW(clock.advance(-1), std::invalid_argument);
}

TEST(SteadyClock, NeverDecreases) {
  SteadyClock clock;
  MonoNs prev = clock.now();
  for (int i = 0; i < 1000; ++i) {
    const MonoNs t = clock.now();
    ASSERT_GE(t, prev);
    prev = t;
  }
}
