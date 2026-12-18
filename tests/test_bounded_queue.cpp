#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

#include "fleet/bounded_queue.hpp"

using namespace fleet;

TEST(BoundedQueue, StartsEmptyWithTheRequestedCapacity) {
  BoundedQueue<int> q(4, OverflowPolicy::RejectNew);
  EXPECT_EQ(q.capacity(), 4U);
  EXPECT_EQ(q.size(), 0U);
  EXPECT_TRUE(q.empty());
  EXPECT_FALSE(q.full());
  EXPECT_EQ(q.dropped(), 0U);
  EXPECT_FALSE(q.try_pop().has_value());
}

TEST(BoundedQueue, ZeroCapacityIsAnError) {
  EXPECT_THROW(BoundedQueue<int>(0, OverflowPolicy::RejectNew), std::invalid_argument);
}

TEST(BoundedQueue, IsFifo) {
  BoundedQueue<int> q(3, OverflowPolicy::RejectNew);
  EXPECT_EQ(q.push(1), PushResult::Ok);
  EXPECT_EQ(q.push(2), PushResult::Ok);
  EXPECT_EQ(q.push(3), PushResult::Ok);
  EXPECT_TRUE(q.full());
  EXPECT_EQ(q.try_pop(), 1);
  EXPECT_EQ(q.try_pop(), 2);
  EXPECT_EQ(q.try_pop(), 3);
  EXPECT_FALSE(q.try_pop().has_value());
}

TEST(BoundedQueue, RejectNewKeepsWhatIsQueuedAndCountsTheLoss) {
  BoundedQueue<int> q(2, OverflowPolicy::RejectNew);
  q.push(1);
  q.push(2);
  EXPECT_EQ(q.push(3), PushResult::Rejected);
  EXPECT_EQ(q.push(4), PushResult::Rejected);
  EXPECT_EQ(q.size(), 2U);
  EXPECT_EQ(q.dropped(), 2U);
  EXPECT_EQ(q.try_pop(), 1);
  EXPECT_EQ(q.try_pop(), 2);
}

TEST(BoundedQueue, DropOldestKeepsTheNewestAndCountsTheLoss) {
  BoundedQueue<int> q(3, OverflowPolicy::DropOldest);
  for (int i = 1; i <= 3; ++i) EXPECT_EQ(q.push(i), PushResult::Ok);
  EXPECT_EQ(q.push(4), PushResult::DroppedOldest);
  EXPECT_EQ(q.push(5), PushResult::DroppedOldest);
  EXPECT_EQ(q.size(), 3U);
  EXPECT_EQ(q.dropped(), 2U);
  EXPECT_EQ(q.try_pop(), 3);
  EXPECT_EQ(q.try_pop(), 4);
  EXPECT_EQ(q.try_pop(), 5);
}

TEST(BoundedQueue, WrapsAroundManyTimesWithoutLosingOrder) {
  //Catches index arithmetic that only works before the first wrap.
  BoundedQueue<int> q(3, OverflowPolicy::RejectNew);
  int next_in = 0;
  int next_out = 0;
  for (int round = 0; round < 100; ++round) {
    EXPECT_EQ(q.push(next_in++), PushResult::Ok);
    EXPECT_EQ(q.push(next_in++), PushResult::Ok);
    EXPECT_EQ(q.try_pop(), next_out++);
    EXPECT_EQ(q.try_pop(), next_out++);
  }
  EXPECT_TRUE(q.empty());
  EXPECT_EQ(q.dropped(), 0U);
}

TEST(BoundedQueue, CapacityOneWorksUnderBothPolicies) {
  BoundedQueue<std::string> keep(1, OverflowPolicy::RejectNew);
  EXPECT_EQ(keep.push("a"), PushResult::Ok);
  EXPECT_EQ(keep.push("b"), PushResult::Rejected);
  EXPECT_EQ(keep.try_pop(), std::string("a"));

  BoundedQueue<std::string> latest(1, OverflowPolicy::DropOldest);
  EXPECT_EQ(latest.push("a"), PushResult::Ok);
  EXPECT_EQ(latest.push("b"), PushResult::DroppedOldest);
  EXPECT_EQ(latest.try_pop(), std::string("b"));
  EXPECT_TRUE(latest.empty());
}

TEST(BoundedQueue, SpaceFreedByPopIsReusable) {
  BoundedQueue<int> q(2, OverflowPolicy::RejectNew);
  q.push(1);
  q.push(2);
  EXPECT_EQ(q.push(3), PushResult::Rejected);
  EXPECT_EQ(q.try_pop(), 1);
  EXPECT_EQ(q.push(3), PushResult::Ok);
  EXPECT_EQ(q.try_pop(), 2);
  EXPECT_EQ(q.try_pop(), 3);
  EXPECT_EQ(q.dropped(), 1U);
}
