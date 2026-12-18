#include <gtest/gtest.h>

#include <stdexcept>

#include "fleet/link_monitor.hpp"

using namespace fleet;

namespace {

LinkConfig config() {
  LinkConfig c;
  c.degraded_after = 300 * kNsPerMs;
  c.safe_stop_after = 1000 * kNsPerMs;
  c.recover_samples = 3;
  return c;
}

//Feeds `n` in-order samples 100 ms apart, starting at seq `first`.
void feed(LinkMonitor& m, FakeClock& clock, std::uint64_t first, int n) {
  for (int i = 0; i < n; ++i) {
    clock.advance_ms(100);
    ASSERT_TRUE(m.on_sample(first + static_cast<std::uint64_t>(i)));
  }
}

}  //namespace

TEST(LinkMonitor, RejectsBadConfig) {
  FakeClock clock;
  LinkConfig c = config();
  c.degraded_after = 0;
  EXPECT_THROW(LinkMonitor(clock, c), std::invalid_argument);
  c = config();
  c.safe_stop_after = c.degraded_after;
  EXPECT_THROW(LinkMonitor(clock, c), std::invalid_argument);
  c = config();
  c.recover_samples = 0;
  EXPECT_THROW(LinkMonitor(clock, c), std::invalid_argument);
}

TEST(LinkMonitor, UnknownRobotIsNotUsable) {
  FakeClock clock;
  LinkMonitor m(clock, config());
  EXPECT_EQ(m.state(), LinkState::SafeStop);
  EXPECT_EQ(m.age(), -1);
}

TEST(LinkMonitor, FirstContactMustEarnNominal) {
  //Coming out of "never heard from" is a recovery like any other.
  FakeClock clock;
  LinkMonitor m(clock, config());
  feed(m, clock, 1, 2);
  EXPECT_EQ(m.state(), LinkState::SafeStop);
  feed(m, clock, 3, 1);
  EXPECT_EQ(m.state(), LinkState::Nominal);
}

TEST(LinkMonitor, AgesFromNominalToDegradedToSafeStopWithNoInput) {
  FakeClock clock;
  LinkMonitor m(clock, config());
  feed(m, clock, 1, 3);
  ASSERT_EQ(m.state(), LinkState::Nominal);
  EXPECT_EQ(m.age(), 0);

  clock.advance_ms(300);  //exactly at the threshold is still Nominal
  EXPECT_EQ(m.state(), LinkState::Nominal);
  clock.advance_ms(1);
  EXPECT_EQ(m.state(), LinkState::Degraded);
  EXPECT_EQ(m.age(), 301 * kNsPerMs);

  clock.advance_ms(699);  //age 1000 ms: still Degraded
  EXPECT_EQ(m.state(), LinkState::Degraded);
  clock.advance_ms(1);
  EXPECT_EQ(m.state(), LinkState::SafeStop);
}

TEST(LinkMonitor, DegradedRecoversWithASingleSample) {
  FakeClock clock;
  LinkMonitor m(clock, config());
  feed(m, clock, 1, 3);
  clock.advance_ms(500);
  ASSERT_EQ(m.state(), LinkState::Degraded);
  EXPECT_TRUE(m.on_sample(4));
  EXPECT_EQ(m.state(), LinkState::Nominal);
}

TEST(LinkMonitor, SafeStopNeedsConsecutiveFreshSamplesToRecover) {
  FakeClock clock;
  LinkMonitor m(clock, config());
  feed(m, clock, 1, 3);
  clock.advance_ms(1500);
  ASSERT_EQ(m.state(), LinkState::SafeStop);

  EXPECT_TRUE(m.on_sample(4));
  EXPECT_EQ(m.state(), LinkState::SafeStop);  //1 of 3
  clock.advance_ms(100);
  EXPECT_TRUE(m.on_sample(5));
  EXPECT_EQ(m.state(), LinkState::SafeStop);  //2 of 3
  clock.advance_ms(100);
  EXPECT_TRUE(m.on_sample(6));
  EXPECT_EQ(m.state(), LinkState::Nominal);   //3 of 3
}

TEST(LinkMonitor, AGapDuringRecoveryStartsTheCountAgain) {
  FakeClock clock;
  LinkMonitor m(clock, config());
  feed(m, clock, 1, 3);
  clock.advance_ms(1500);
  ASSERT_EQ(m.state(), LinkState::SafeStop);

  EXPECT_TRUE(m.on_sample(4));
  clock.advance_ms(100);
  EXPECT_TRUE(m.on_sample(5));  //2 of 3
  clock.advance_ms(400);        //link went quiet for longer than degraded_after
  EXPECT_TRUE(m.on_sample(6));  //counts as 1 of 3 again
  EXPECT_EQ(m.state(), LinkState::SafeStop);
  clock.advance_ms(100);
  EXPECT_TRUE(m.on_sample(7));
  EXPECT_EQ(m.state(), LinkState::SafeStop);
  clock.advance_ms(100);
  EXPECT_TRUE(m.on_sample(8));
  EXPECT_EQ(m.state(), LinkState::Nominal);
}

TEST(LinkMonitor, RecoveredLinkStillAgesOut) {
  FakeClock clock;
  LinkMonitor m(clock, config());
  feed(m, clock, 1, 3);
  ASSERT_EQ(m.state(), LinkState::Nominal);
  clock.advance_ms(2000);
  EXPECT_EQ(m.state(), LinkState::SafeStop);
}

TEST(LinkMonitor, ReorderedAndDuplicateSamplesDoNotRefreshTheLink) {
  FakeClock clock;
  LinkMonitor m(clock, config());
  feed(m, clock, 10, 3);  //seq 10, 11, 12
  ASSERT_EQ(m.state(), LinkState::Nominal);

  clock.advance_ms(400);
  EXPECT_FALSE(m.on_sample(12));  //duplicate
  EXPECT_FALSE(m.on_sample(11));  //late arrival
  EXPECT_EQ(m.rejected(), 2U);
  EXPECT_EQ(m.state(), LinkState::Degraded);
  EXPECT_EQ(m.age(), 400 * kNsPerMs);

  EXPECT_TRUE(m.on_sample(13));
  EXPECT_EQ(m.state(), LinkState::Nominal);
  EXPECT_EQ(m.age(), 0);
}

TEST(LinkMonitor, ResetForgetsSequenceAndGoesBackToSafeStop) {
  FakeClock clock;
  LinkMonitor m(clock, config());
  feed(m, clock, 100, 3);
  ASSERT_EQ(m.state(), LinkState::Nominal);

  m.reset();  //robot rebooted: its seq starts again from 1
  EXPECT_EQ(m.state(), LinkState::SafeStop);
  EXPECT_EQ(m.age(), -1);
  feed(m, clock, 1, 3);
  EXPECT_EQ(m.state(), LinkState::Nominal);
}
