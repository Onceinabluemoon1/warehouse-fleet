#include "fleet/lease.hpp"

#include "fleet/todo.hpp"

namespace fleet {

LeaseHolder::LeaseHolder(const Clock& clock, Cell start) : clock_(clock) {
  (void)clock_;
  (void)start;
  FLEET_TODO();
}

void LeaseHolder::grant(const std::vector<Cell>& path, MonoNs duration) {
  (void)path;
  (void)duration;
  FLEET_TODO();
}

void LeaseHolder::renew(MonoNs duration) {
  (void)duration;
  FLEET_TODO();
}

void LeaseHolder::revoke() { FLEET_TODO(); }

bool LeaseHolder::may_enter(Cell next) const {
  (void)next;
  FLEET_TODO();
}

void LeaseHolder::enter(Cell next) {
  (void)next;
  FLEET_TODO();
}

bool LeaseHolder::live() const { FLEET_TODO(); }

Cell LeaseHolder::current() const { FLEET_TODO(); }

std::size_t LeaseHolder::remaining() const { FLEET_TODO(); }

}  //namespace fleet
