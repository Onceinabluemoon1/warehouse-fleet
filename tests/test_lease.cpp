#include <gtest/gtest.h>

#include <stdexcept>

#include "fleet/lease.hpp"

using namespace fleet;

namespace {
constexpr MonoNs kLease = 500 * kNsPerMs;
}

TEST(Lease, NoLeaseMeansNoMovement) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  EXPECT_FALSE(h.live());
  EXPECT_EQ(h.current(), (Cell{0, 0}));
  EXPECT_EQ(h.remaining(), 0U);
  EXPECT_FALSE(h.may_enter({1, 0}));
  EXPECT_THROW(h.enter({1, 0}), std::logic_error);
}

TEST(Lease, RobotFollowsTheLeasedPathInOrder) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}, {2, 0}, {2, 1}}, kLease);
  EXPECT_TRUE(h.live());
  EXPECT_EQ(h.remaining(), 3U);
  EXPECT_FALSE(h.may_enter({2, 0}));  //not the next cell
  EXPECT_FALSE(h.may_enter({0, 1}));  //adjacent but not leased
  ASSERT_TRUE(h.may_enter({1, 0}));
  h.enter({1, 0});
  EXPECT_EQ(h.current(), (Cell{1, 0}));
  h.enter({2, 0});
  h.enter({2, 1});
  EXPECT_EQ(h.remaining(), 0U);
  EXPECT_FALSE(h.may_enter({2, 2}));  //end of lease
  EXPECT_THROW(h.enter({2, 2}), std::logic_error);
}

TEST(Lease, ExpiresExactlyAtGrantPlusDuration) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}, {2, 0}}, kLease);
  clock.advance(kLease - 1);
  EXPECT_TRUE(h.may_enter({1, 0}));
  clock.advance(1);
  EXPECT_FALSE(h.live());
  EXPECT_FALSE(h.may_enter({1, 0}));
  EXPECT_EQ(h.remaining(), 0U);
  EXPECT_THROW(h.enter({1, 0}), std::logic_error);
}

TEST(Lease, RobotStopsWhereItIsWhenTheLeaseRunsOut) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}, {2, 0}, {3, 0}}, kLease);
  h.enter({1, 0});
  clock.advance(kLease);
  EXPECT_EQ(h.current(), (Cell{1, 0}));
  EXPECT_FALSE(h.may_enter({2, 0}));
}

TEST(Lease, RenewExtendsALiveLeaseFromNow) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}}, kLease);
  clock.advance(kLease - 1);
  h.renew(kLease);
  clock.advance(kLease - 1);
  EXPECT_TRUE(h.may_enter({1, 0}));
  clock.advance(1);
  EXPECT_FALSE(h.live());
}

TEST(Lease, RenewCannotReviveAnExpiredLease) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}}, kLease);
  clock.advance(kLease);
  h.renew(kLease);
  EXPECT_FALSE(h.live());
  EXPECT_FALSE(h.may_enter({1, 0}));
}

TEST(Lease, RevokeStopsMovementImmediately) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}, {2, 0}}, kLease);
  h.enter({1, 0});
  h.revoke();
  EXPECT_FALSE(h.live());
  EXPECT_FALSE(h.may_enter({2, 0}));
  EXPECT_EQ(h.current(), (Cell{1, 0}));
}

TEST(Lease, NewGrantReplacesTheOldOneAndStartsFromTheCurrentCell) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}, {2, 0}}, kLease);
  h.enter({1, 0});
  h.grant({{1, 1}}, kLease);
  EXPECT_FALSE(h.may_enter({2, 0}));
  EXPECT_TRUE(h.may_enter({1, 1}));
  EXPECT_EQ(h.remaining(), 1U);
}

TEST(Lease, AfterExpiryANewGrantWorks) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}}, kLease);
  clock.advance(kLease);
  h.grant({{0, 1}}, kLease);
  EXPECT_TRUE(h.may_enter({0, 1}));
}

TEST(Lease, RejectsPathsThatAreNotConnectedStepsFromTheCurrentCell) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  EXPECT_THROW(h.grant({}, kLease), std::invalid_argument);
  EXPECT_THROW(h.grant({{2, 0}}, kLease), std::invalid_argument);          //not adjacent to the robot
  EXPECT_THROW(h.grant({{1, 1}}, kLease), std::invalid_argument);          //diagonal
  EXPECT_THROW(h.grant({{0, 0}}, kLease), std::invalid_argument);          //the cell it is already in
  EXPECT_THROW(h.grant({{1, 0}, {3, 0}}, kLease), std::invalid_argument);  //gap inside the path
  EXPECT_THROW(h.grant({{1, 0}}, 0), std::invalid_argument);
  EXPECT_FALSE(h.live());
}

TEST(Lease, ARejectedGrantLeavesTheCurrentLeaseAlone) {
  FakeClock clock;
  LeaseHolder h(clock, {0, 0});
  h.grant({{1, 0}}, kLease);
  EXPECT_THROW(h.grant({{5, 5}}, kLease), std::invalid_argument);
  EXPECT_TRUE(h.may_enter({1, 0}));
}
