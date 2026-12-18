#include "fleet/link_monitor.hpp"

#include "fleet/todo.hpp"

namespace fleet {

LinkMonitor::LinkMonitor(const Clock& clock, LinkConfig config) : clock_(clock), config_(config) {
  (void)clock_;
  (void)config_;
  FLEET_TODO();
}

bool LinkMonitor::on_sample(std::uint64_t seq) {
  (void)seq;
  FLEET_TODO();
}

void LinkMonitor::reset() { FLEET_TODO(); }

LinkState LinkMonitor::state() const { FLEET_TODO(); }

MonoNs LinkMonitor::age() const { FLEET_TODO(); }

std::uint64_t LinkMonitor::rejected() const { FLEET_TODO(); }

}  //namespace fleet
