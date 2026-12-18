#pragma once
#include <cstdint>

#include "fleet/clock.hpp"

namespace fleet {

//Health of one robot's telemetry link, as seen by the gateway.
enum class LinkState {
  Nominal,   //fresh data: the planner may assign tasks to this robot
  Degraded,  //data is getting old: keep current task, assign nothing new
  SafeStop,  //data is too old to act on: treat the robot as stopped and blocking its cell
};

struct LinkConfig {
  MonoNs degraded_after = 300 * kNsPerMs;  //age of newest sample that makes the link Degraded
  MonoNs safe_stop_after = 1 * kNsPerSec;  //age that makes it SafeStop
  //After a SafeStop, this many accepted samples in a row, each arriving while the link is still fresh, are required before the state returns to Nominal.
  int recover_samples = 5;
};

//Tracks how old the newest telemetry sample is and turns that age into a LinkState.
class LinkMonitor {
 public:
  LinkMonitor(const Clock& clock, LinkConfig config);

  bool on_sample(std::uint64_t seq);
  void reset();

  LinkState state() const;

  //Age of the newest accepted sample; -1 if there is none.
  MonoNs age() const;

  //Samples refused because their seq was not newer than the last accepted.
  std::uint64_t rejected() const;

 private:
  const Clock& clock_;
  LinkConfig config_;
  //TODO(task 2): last accepted seq and time, recovery bookkeeping, rejected counter.
};

}  //namespace fleet
