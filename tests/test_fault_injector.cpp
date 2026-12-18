#include <gtest/gtest.h>

#include <algorithm>
#include <stdexcept>

#include "fleet/fault_injector.hpp"

using namespace fleet;

TEST(FaultInjector, CleanLinkDeliversEverythingImmediately) {
  FaultInjector f(FaultPlan{}, 1);
  for (MonoNs t = 0; t < 100; ++t) {
    const auto out = f.schedule(t);
    ASSERT_EQ(out.size(), 1U);
    EXPECT_EQ(out[0], t);
  }
  EXPECT_EQ(f.sent(), 100U);
  EXPECT_EQ(f.dropped(), 0U);
}

TEST(FaultInjector, SameSeedGivesTheSameRun) {
  FaultPlan plan;
  plan.loss = 0.2;
  plan.duplicate = 0.1;
  plan.delay_max = 50 * kNsPerMs;
  FaultInjector a(plan, 513), b(plan, 513), c(plan, 514);
  bool differs = false;
  for (MonoNs t = 0; t < 500; ++t) {
    const auto x = a.schedule(t);
    EXPECT_EQ(x, b.schedule(t));
    if (x != c.schedule(t)) differs = true;
  }
  EXPECT_TRUE(differs);
}

TEST(FaultInjector, RatesAreRoughlyHonoured) {
  FaultPlan plan;
  plan.loss = 0.25;
  plan.duplicate = 0.5;
  FaultInjector f(plan, 7);
  for (int i = 0; i < 20000; ++i) f.schedule(0);
  EXPECT_NEAR(static_cast<double>(f.dropped()) / 20000.0, 0.25, 0.02);
  EXPECT_NEAR(static_cast<double>(f.duplicated()) / static_cast<double>(20000 - f.dropped()), 0.5, 0.02);
}

TEST(FaultInjector, DelayStaysInsideTheConfiguredRange) {
  FaultPlan plan;
  plan.delay_min = 5 * kNsPerMs;
  plan.delay_max = 20 * kNsPerMs;
  FaultInjector f(plan, 3);
  MonoNs lo = plan.delay_max, hi = 0;
  for (int i = 0; i < 5000; ++i) {
    const MonoNs d = f.schedule(1000)[0] - 1000;
    ASSERT_GE(d, plan.delay_min);
    ASSERT_LE(d, plan.delay_max);
    lo = std::min(lo, d);
    hi = std::max(hi, d);
  }
  EXPECT_LT(lo, 6 * kNsPerMs);
  EXPECT_GT(hi, 19 * kNsPerMs);
}

TEST(FaultInjector, BlackoutDropsEverythingInsideTheWindowOnly) {
  FaultPlan plan;
  plan.blackouts = {{100, 200}};
  FaultInjector f(plan, 1);
  EXPECT_EQ(f.schedule(99).size(), 1U);
  EXPECT_TRUE(f.schedule(100).empty());
  EXPECT_TRUE(f.schedule(199).empty());
  EXPECT_EQ(f.schedule(200).size(), 1U);
  EXPECT_EQ(f.dropped(), 2U);
}

TEST(FaultInjector, RejectsBadPlans) {
  FaultPlan p;
  p.loss = 1.5;
  EXPECT_THROW(FaultInjector(p, 1), std::invalid_argument);
  p = FaultPlan{};
  p.delay_min = 10;
  p.delay_max = 5;
  EXPECT_THROW(FaultInjector(p, 1), std::invalid_argument);
  p = FaultPlan{};
  p.blackouts = {{200, 100}};
  EXPECT_THROW(FaultInjector(p, 1), std::invalid_argument);
}
