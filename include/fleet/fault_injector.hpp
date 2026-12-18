#pragma once
#include <cstdint>
#include <utility>
#include <vector>

#include "fleet/clock.hpp"

namespace fleet {

//What the link does to each datagram. Rates are probabilities in [0, 1].
struct FaultPlan {
  double loss = 0.0;
  double duplicate = 0.0;
  MonoNs delay_min = 0;
  MonoNs delay_max = 0;                               //each copy is delayed by a uniform draw in [delay_min, delay_max]
  std::vector<std::pair<MonoNs, MonoNs>> blackouts;  //[start, end) windows in which everything is dropped
};

//Decides the fate of each datagram from a seed, so a failing run can be replayed exactly on any platform.
class FaultInjector {
 public:
  FaultInjector(FaultPlan plan, std::uint64_t seed);
  std::vector<MonoNs> schedule(MonoNs now);  //delivery times for one datagram sent at `now`; empty means dropped
  std::uint64_t sent() const { return sent_; }
  std::uint64_t dropped() const { return dropped_; }
  std::uint64_t duplicated() const { return duplicated_; }

 private:
  double uniform();  //[0, 1)
  FaultPlan plan_;
  std::uint64_t state_;
  std::uint64_t sent_ = 0, dropped_ = 0, duplicated_ = 0;
};

}  //namespace fleet
